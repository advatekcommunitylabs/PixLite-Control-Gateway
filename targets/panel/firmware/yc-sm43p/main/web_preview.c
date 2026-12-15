#include "web_preview.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "profile_web.h"
#include "profile_auth.h"

typedef struct {
    const char *route;
    const char *content_type;
    const char *cache_control;
    const unsigned char *body;
    size_t length;
} web_asset_t;

#include "web_assets.h"

static char *trim(char *text)
{
    while (isspace((unsigned char)*text)) {
        ++text;
    }
    char *end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1])) {
        *--end = '\0';
    }
    return text;
}

static bool accepts_gzip(httpd_req_t *request)
{
    char header[256];
    if (httpd_req_get_hdr_value_str(request, "Accept-Encoding", header, sizeof(header)) != ESP_OK) {
        return false;
    }
    char *state = NULL;
    for (char *token = strtok_r(header, ",", &state); token != NULL; token = strtok_r(NULL, ",", &state)) {
        char *quality = strchr(token, ';');
        if (quality != NULL) {
            *quality++ = '\0';
        }
        if (strcasecmp(trim(token), "gzip") != 0) {
            continue;
        }
        if (quality == NULL) {
            return true;
        }
        quality = trim(quality);
        if (strncasecmp(quality, "q=", 2) != 0) {
            return false;
        }
        char *end;
        double value = strtod(quality + 2, &end);
        return *end == '\0' && value > 0 && value <= 1;
    }
    return false;
}

static esp_err_t send_asset(httpd_req_t *request)
{
    const char *route = request->uri;
    size_t length = strcspn(route, "?");
    if (length == 1 && route[0] == '/') {
        route = "/index.html";
        length = strlen(route);
    }
    for (size_t i = 0; i < sizeof(web_assets) / sizeof(web_assets[0]); ++i) {
        const web_asset_t *asset = &web_assets[i];
        if (strlen(asset->route) != length || memcmp(asset->route, route, length) != 0) {
            continue;
        }
        httpd_resp_set_hdr(request, "Vary", "Accept-Encoding");
        if (!accepts_gzip(request)) {
            httpd_resp_set_status(request, "406 Not Acceptable");
            return httpd_resp_sendstr(request, "This preview requires Accept-Encoding: gzip.");
        }
        httpd_resp_set_type(request, asset->content_type);
        httpd_resp_set_hdr(request, "Content-Encoding", "gzip");
        httpd_resp_set_hdr(request, "Cache-Control", asset->cache_control);
        httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");
        return httpd_resp_send(request, (const char *)asset->body, asset->length);
    }
    return httpd_resp_send_err(request, HTTPD_404_NOT_FOUND, "Preview asset not found");
}

esp_err_t web_preview_start(void)
{
    esp_err_t result = profile_auth_start();
    if (result != ESP_OK) return result;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;
    config.stack_size = 10240;
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.max_open_sockets = 3;
    config.max_uri_handlers = 26;
#ifdef ESP_PLATFORM
    config.max_uri_handlers += 5;
#endif
#ifdef ADVATEK_OTA_WEB_BENCH
    config.max_uri_handlers += 4;
#endif
    config.lru_purge_enable = true;
    config.recv_wait_timeout = 3;
    config.send_wait_timeout = 3;
    httpd_handle_t server = NULL;
    result = httpd_start(&server, &config);
    if (result != ESP_OK) {
        return result;
    }
    const httpd_uri_t assets = {
        .uri = "/*",
        .method = HTTP_GET,
        .handler = send_asset,
    };
    result = profile_web_register(server);
    if (result == ESP_OK) {
        result = httpd_register_uri_handler(server, &assets);
    }
    if (result != ESP_OK) {
        httpd_stop(server);
    }
    return result;
}
