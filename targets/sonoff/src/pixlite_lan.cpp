/* SPDX-License-Identifier: MIT */
#include "pixlite_lan.h"
#include "pixlite_digest.h"
#include "pixlite_gateway_target.h"
#include "pixlite_workspace.h"
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "mbedtls/platform_util.h"
#include "mbedtls/sha256.h"
#include "nvs.h"
#include <memory>
#include <new>

namespace {
// Only the serial main loop starts/stops this server. Stop joins the HTTP
// task before replacing the password equivalent or its replay counters.
httpd_handle_t server = nullptr;
bool enabled = false;
int64_t retry_after = 0;
char verifier[65]{};
pg_digest::Challenge pool[4]{};
unsigned next_nonce = 0;
unsigned failures = 0;
int64_t blocked_until = 0;

void encode_hex(const uint8_t *bytes, size_t count, char *out)
{
    constexpr char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < count; ++i) {
        *out++ = digits[bytes[i] >> 4];
        *out++ = digits[bytes[i] & 15];
    }
    *out = 0;
}

bool digest(const char *s, char *out)
{
    uint8_t bytes[32];
    if (mbedtls_sha256(reinterpret_cast<const uint8_t *>(s), strlen(s), bytes, 0)) return false;
    encode_hex(bytes, sizeof(bytes), out);
    return true;
}

// IDF listens on wildcard addresses. Reject non-Ethernet sockets on accept
// and check the current address again on every keep-alive request.
bool wired(int socket, char *ip)
{
    esp_netif_t *eth = esp_netif_get_handle_from_ifkey("ETH_DEF");
    esp_netif_ip_info_t info{};
    sockaddr_storage local{};
    socklen_t size = sizeof(local);
    if (!eth || !esp_netif_is_netif_up(eth) || esp_netif_get_ip_info(eth, &info) != ESP_OK ||
        !info.ip.addr || getsockname(socket, reinterpret_cast<sockaddr *>(&local), &size)) return false;
    uint32_t address = 0;
    if (local.ss_family == AF_INET) address = reinterpret_cast<sockaddr_in *>(&local)->sin_addr.s_addr;
#if LWIP_IPV6
    else if (local.ss_family == AF_INET6) {
        const auto &addr = reinterpret_cast<sockaddr_in6 *>(&local)->sin6_addr;
        if (!IN6_IS_ADDR_V4MAPPED(&addr)) return false;
        memcpy(&address, &addr.s6_addr[12], sizeof(address));
    }
#endif
    return address == info.ip.addr && (!ip || inet_ntop(AF_INET, &address, ip, INET_ADDRSTRLEN));
}

bool header_is(httpd_req_t *req, const char *name, const char *expected)
{
    char value[80];
    return httpd_req_get_hdr_value_str(req, name, value, sizeof(value)) == ESP_OK && !strcmp(value, expected);
}

esp_err_t reply(httpd_req_t *req, const char *status)
{
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "text/plain");
    return httpd_resp_sendstr(req, status);
}

esp_err_t challenge(httpd_req_t *req, int64_t now)
{
    auto &entry = pool[next_nonce++ % 4];
    uint8_t random[16];
    esp_fill_random(random, sizeof(random));
    encode_hex(random, sizeof(random), entry.nonce);
    entry.last = 0;
    entry.until = now + 900000000LL;
    char value[160];
    snprintf(value, sizeof(value), "Digest realm=\"%s\", algorithm=SHA-256, qop=\"auth\", nonce=\"%s\"",
             pg_digest::realm, entry.nonce);
    httpd_resp_set_hdr(req, "WWW-Authenticate", value);
    return reply(req, "401 Unauthorized");
}

bool chunk(void *context, const char *data)
{
    return httpd_resp_sendstr_chunk(static_cast<httpd_req_t *>(context), data) == ESP_OK;
}

// Reject deep or ambiguous JSON before calling the recursive cJSON parser.
bool shallow(const char *body, size_t size)
{
    int depth = 0;
    bool quoted = false;
    if (memchr(body, 0, size) || strstr(body, "\\u0000")) return false;
    for (size_t i = 0; i < size; ++i) {
        const char c = body[i];
        if (quoted && c == '\\') { ++i; continue; }
        if (c == '"') quoted = !quoted;
        if (quoted) continue;
        if ((c == '[' || c == '{') && ++depth > 5) return false;
        if ((c == ']' || c == '}') && --depth < 0) return false;
    }
    return !depth && !quoted;
}

esp_err_t change(httpd_req_t *req)
{
    // The HTTP task parses one request at a time. Do not put a sixteen-row
    // JSON body on the task stack alongside the TLS and flash callbacks.
    if (!req->content_len || req->content_len > 6144) return reply(req, "400 Bad Request");
    std::unique_ptr<char[]> buffer(new (std::nothrow) char[req->content_len + 1]);
    if (!buffer) return reply(req, "503 Service Unavailable");
    char *body = buffer.get();
    size_t seen = 0;
    while (seen < req->content_len) {
        int n = httpd_req_recv(req, body + seen, req->content_len - seen);
        if (n <= 0) return ESP_FAIL;
        seen += n;
    }
    body[seen] = 0;
    if (!shallow(body, seen)) return reply(req, "400 Bad Request");
    cJSON *request = cJSON_ParseWithLengthOpts(body, seen+1, nullptr, true);
    const int status = cJSON_IsObject(request) ? pg_gateway_change(request) : 400;
    cJSON_Delete(request);
    return reply(req, status == 200 ? "200 OK" : status == 202 ? "202 Accepted" :
        status == 507 ? "507 Insufficient Storage" : status == 409 ? "409 Conflict" :
        status == 503 ? "503 Service Unavailable" : "400 Bad Request");
}

esp_err_t handle(httpd_req_t *req)
{
    char ip[INET_ADDRSTRLEN], origin[32];
    const bool write = req->method == HTTP_POST;
    const bool root = !strcmp(req->uri, "/");
    if (!wired(httpd_req_to_sockfd(req), ip) || !header_is(req, "Host", ip) ||
        (!root && strcmp(req->uri, "/api"))) return reply(req, "403 Forbidden");
    snprintf(origin, sizeof(origin), "http://%s", ip);
    if (write && (!header_is(req, "Origin", origin) || !header_is(req, "X-Gateway", "1") ||
        !header_is(req, "Content-Type", "application/json"))) return reply(req, "403 Forbidden");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
    char auth[768];
    const auto now = esp_timer_get_time();
    if (now < blocked_until) return reply(req, "429 Too Many Requests");
    if (httpd_req_get_hdr_value_str(req, "Authorization", auth, sizeof(auth)) != ESP_OK)
        return challenge(req, now);
    if (!pg_digest::verify(auth, write ? "POST" : "GET", req->uri, verifier, pool, 4, now, digest)) {
        if (++failures >= 5) {
            blocked_until = now + 5000000;
            failures = 0;
        }
        return challenge(req, now);
    }
    failures = 0;
    if (root) {
        httpd_resp_set_type(req, "text/html; charset=utf-8");
        httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
        httpd_resp_set_hdr(req, "Content-Security-Policy", pg_workspace_csp);
        return httpd_resp_send(req, reinterpret_cast<const char *>(pg_workspace), sizeof(pg_workspace));
    }
    if (write) return change(req);
    httpd_resp_set_type(req, "application/json");
    // Only authenticated reads may request a conditional overview. A
    // missing or overlong header takes the ordinary full snapshot path.
    char token[41];
    const bool watch = httpd_req_get_hdr_value_str(req, "X-Gateway-Watch", token, sizeof(token)) == ESP_OK;
    if (!pg_gateway_state(chunk, req, watch ? token : nullptr)) return ESP_FAIL;
    return httpd_resp_send_chunk(req, nullptr, 0);
}

bool start()
{
    if (!pg_digest::hex(verifier, 64)) return false;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;
    config.max_req_hdr_len = 2048;
    config.max_open_sockets = 2;
    config.max_uri_handlers = 3;
    config.lru_purge_enable = true;
    config.stack_size = 8192;
    config.recv_wait_timeout = config.send_wait_timeout = 3;
    config.open_fn = [](httpd_handle_t, int fd) -> esp_err_t { return wired(fd, nullptr) ? ESP_OK : ESP_FAIL; };
    if (httpd_start(&server, &config) != ESP_OK) { server = nullptr; return false; }
    for (int i = 0; i < 3; ++i) {
        httpd_uri_t route{};
        route.uri = i ? "/api" : "/";
        route.method = i == 2 ? HTTP_POST : HTTP_GET;
        route.handler = handle;
        if (httpd_register_uri_handler(server, &route) != ESP_OK) {
            httpd_stop(server);
            server = nullptr;
            return false;
        }
    }
    return true;
}
}

// USB reads back the saved preference even on an unconnected bench.
bool pg_lan_enabled() { return enabled; }

void pg_lan_poll()
{
    // FUNC_INIT runs before the TCP/IP mailbox exists. Starting HTTP there
    // crashes on every reboot with a saved password, eventually forcing recovery.
    if (!enabled || server || esp_timer_get_time() < retry_after) return;
    esp_netif_t *eth = esp_netif_get_handle_from_ifkey("ETH_DEF");
    esp_netif_ip_info_t info{};
    if (!eth || !esp_netif_is_netif_up(eth) || esp_netif_get_ip_info(eth, &info) != ESP_OK ||
        !info.ip.addr) return;
    if (!start()) retry_after = esp_timer_get_time() + 5000000;
}

void pg_lan_init()
{
    nvs_handle_t nvs;
    if (nvs_open("pg_web", NVS_READONLY, &nvs) != ESP_OK) return;
    size_t bytes = sizeof(verifier);
    const bool ready = nvs_get_str(nvs, "digest", verifier, &bytes) == ESP_OK && bytes == sizeof(verifier);
    nvs_close(nvs);
    enabled = ready && pg_digest::hex(verifier, 64);
}

bool pg_lan_set(const char *value)
{
    const bool disable = !strcmp(value, "off");
    if (!disable && !pg_digest::hex(value, 64)) return false;
    if (server && httpd_stop(server) != ESP_OK) return false;
    server = nullptr;
    enabled = false;
    retry_after = 0;
    failures = 0;
    blocked_until = 0;
    for (auto &entry : pool) entry = {};
    mbedtls_platform_zeroize(verifier, sizeof(verifier));
    nvs_handle_t nvs;
    if (nvs_open("pg_web", NVS_READWRITE, &nvs) != ESP_OK) return false;
    const char *requested = disable ? "" : value;
    size_t bytes = sizeof(verifier);
    const bool saved = nvs_set_str(nvs, "digest", requested) == ESP_OK && nvs_commit(nvs) == ESP_OK &&
        nvs_get_str(nvs, "digest", verifier, &bytes) == ESP_OK && !strcmp(verifier, requested);
    nvs_close(nvs);
    enabled = saved && !disable;
    return saved;
}
