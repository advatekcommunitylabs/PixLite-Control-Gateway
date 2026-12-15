#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "esp_err.h"
#include "cJSON.h"

enum { HTTP_TRANSPORT_OVER_TCP = 0, HTTP_TRANSPORT_OVER_SSL = 1, HTTP_METHOD_GET, HTTP_METHOD_POST,
    HTTP_EVENT_ON_CONNECTED, HTTP_EVENT_ON_HEADER };
static bool fixture_http, fixture_ws;
#include "../main/panel_services.h"
bool panel_services_available(void) {return true;}
bool panel_services_http(void) {return fixture_http;}
bool panel_services_read(panel_services_t *settings) {*settings=(panel_services_t){.revision=1,.http=fixture_http};return true;}
struct ifreq { char ifr_name[8]; };
typedef int esp_netif_t;
typedef struct { int event_id; void *user_data; const char *header_key, *header_value; } esp_http_client_event_t;
typedef struct {
    const char *host, *path, *query, *cert_pem, *common_name;
    struct ifreq *if_name;
    int port, transport_type, method, timeout_ms, max_authorization_retries, buffer_size;
    bool disable_auto_redirect, skip_cert_common_name_check;
    esp_err_t (*event_handler)(esp_http_client_event_t *);
    void *user_data;
} esp_http_client_config_t;
typedef int *esp_http_client_handle_t;

const char pixlite_ca[] asm("_binary_pixlite_ca_pem_start") = "fixture only";
static const char version_response[] = "{\"resp\":\"version\",\"result\":{\"prodFamily\":1349089331,"
    "\"apiVer\":[{\"maj\":\"v1\",\"min\":[0,9]}],\"operUser\":{\"en\":true,\"authReqd\":true}}}";
static const char identity_response[] = "{\"resp\":\"constantRead\",\"id\":1,\"result\":{\"constant\":{\"dev\":"
    "{\"prodFamily\":1349089331,\"macAddr\":\"02-AB-CD-EF-00-01\"}}}}";
static const char power_identity_response[] = "{\"resp\":\"constantRead\",\"id\":1,\"result\":{\"constant\":{\"dev\":"
    "{\"prodFamily\":1349089331,\"macAddr\":\"02-AB-CD-EF-00-01\",\"prodName\":\"PixLite A4-S Mk3\","
    "\"pixPorts\":4,\"pwrOut\":true,\"pwrBanksIn\":1,\"pwrPixVolts\":true}}}}";
static const char power_response[] = "{\"resp\":\"statisticRead\",\"id\":7,\"result\":{\"statistic\":"
    "{\"dev\":{\"bankVolt\":[12000]},\"pixPwrOuts\":{\"current\":[0,1000,6000,null],"
    "\"voltage\":[11900,11800,11700,11600],\"stat\":[\"Good\",\"OvrCur\",\"Inactv\",\"Future\"],"
    "\"fuseGood\":[true,true,true,true]}}}}";
static const char legacy_power_version[] = "{\"resp\":\"version\",\"result\":{\"prodFamily\":1349089331,"
    "\"apiVer\":[{\"maj\":\"v1\",\"min\":[0,6]}],\"operUser\":{\"en\":true,\"authReqd\":true}}}";
static const char legacy_power_response[] = "{\"resp\":\"statisticRead\",\"id\":7,\"result\":{\"statistic\":"
    "{\"pixPwrOuts\":{\"current\":[0,1000,6000,7000],\"fuseGood\":[true,false,true,false]}}}}";
static const char catalogue_response[] = "{\"resp\":\"fileList\",\"id\":2,\"result\":{\"files\":["
    "{\"file\":\"Rainbow.scn\",\"attr\":\"v\",\"size\":32},{\"file\":\"Late.pl\",\"attr\":\"h\",\"size\":0},"
    "{\"file\":\"Show.pl\",\"attr\":\"v\",\"size\":1}]}}";
static const char no_card_response[] = "{\"resp\":\"fileList\",\"id\":2,\"err\":{\"code\":14,\"msg\":\"Card not found\"}}";
static const char status_response[] = "{\"resp\":\"statusRead\",\"id\":3,\"result\":{\"status\":{\"mode\":\"live\","
    "\"outInt\":[{\"out\":\"Pix\",\"progPri\":\"Lo\",\"fc\":[160,96]}]}}}";
static const char statistics_response[] = "{\"resp\":\"statisticRead\",\"id\":6,\"result\":{\"statistic\":{\"dev\":{\"cpu\":0}}}}";
static const char power_statistics_response[] = "{\"resp\":\"statisticRead\",\"id\":6,\"result\":{\"statistic\":"
    "{\"dev\":{\"cpu\":0,\"bankVolt\":[12000]},\"pixPwrOuts\":{\"current\":[0,1000,6000,null],"
    "\"voltage\":[11900,11800,11700,11600],\"stat\":[\"Good\",\"OvrCur\",\"Inactv\",\"Future\"]}}}}";
static const char playback_ack[] = "{\"resp\":\"modePlayback\",\"id\":4,\"result\":{\"status\":{\"mode\":\"playback\"}}}";
static const char playback_readback[] = "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"mode\":\"playback\","
    "\"params\":{\"op\":\"File\",\"file\":\"Rainbow.scn\",\"cnt\":1},\"state\":{\"cont\":false,\"paus\":false}}}}";
static const char playlist_readback[] = "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"mode\":\"playback\","
    "\"params\":{\"op\":\"File\",\"file\":\"Show.pl\",\"cnt\":0},\"state\":{\"cont\":true,\"op\":\"File\",\"file\":\"Rainbow.scn\"}}}}";
static const char blank_readback[] = "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"mode\":\"playback\","
    "\"params\":{\"op\":\"Blank\",\"durMs\":0},\"state\":{\"cont\":true}}}}";
static const char live_ack[] = "{\"resp\":\"modeLive\",\"id\":4,\"result\":{\"status\":{\"mode\":\"live\"}}}";
static const char live_readback[] = "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"mode\":\"live\"}}}";
static int calls, socket_handle, status = 200;
static int opens, catalogue_writes, status_writes, playback_writes;
static bool link = true, complete, fail_tls, reconnect, no_card, oversized, incomplete_status;
static bool peer_closes, closed;
static const char *expected_certificate_name;
static const char *incoming, *fixture_action_ack, *fixture_action_readback;
static bool lose_write, authorize = true, revoke_after_version, revoke_on_open, playlist, wrong_readback, blank, live;
static int64_t fixture_now;
static void (*wait_hook)(void);
static void (*read_hook)(void);
static unsigned response_reads;
#define pdMS_TO_TICKS(ms) (ms)
static void vTaskDelay(unsigned ms) {
    fixture_now += (int64_t)ms * 1000;
    if (wait_hook) wait_hook();
}
static bool expire_on_write_open;
static bool expect_statistics, expect_status_only, expect_diagnostics_only;
static unsigned statistics_writes, intensity_writes;
static bool expect_power_identity, expect_power, unsupported_power, legacy_power;
static bool revoke_power_on_open;
static unsigned power_writes;
static bool expect_colour, changed_colour_layout, malformed_colour_layout, wrong_colour_readback;
static unsigned colour_writes, colour_layout_reads;
static const char colour_layout_response[] = "{\"resp\":\"configRead\",\"id\":8,\"result\":{\"saved\":true,\"config\":{\"pix\":{\"pixType\":\"WS2811\",\"colorType\":\"RGBWX\"}}}}";
static const char changed_colour_response[] = "{\"resp\":\"configRead\",\"id\":8,\"result\":{\"saved\":true,\"config\":{\"pix\":{\"pixType\":\"SK6812\",\"colorType\":\"RGBWX\"}}}}";
static const char colour_readback[] = "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"mode\":\"playback\",\"params\":{\"op\":\"Color\",\"color\":[1,2,3,4,5],\"colorRes\":\"8Bit\"},\"state\":{\"cont\":true}}}}";
static bool expect_intensity, intensity_release, other_output_changed, malformed_intensity;
static const char intensity_before[] = "{\"resp\":\"statusRead\",\"id\":3,\"result\":{\"status\":{\"outInt\":["
    "{\"out\":\"Pix\",\"progPri\":\"Hi\",\"fc\":[255,96]},"
    "{\"out\":\"Aux:1\",\"progPri\":\"Lo\",\"fc\":[122,32]}]}}}";
static const char intensity_set[] = "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"outInt\":["
    "{\"out\":\"Pix\",\"progPri\":\"Hi\",\"fc\":[200,128]},"
    "{\"out\":\"Aux:1\",\"progPri\":\"Lo\",\"fc\":[55,32]}]}}}";
static const char intensity_released[] = "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"outInt\":["
    "{\"out\":\"Pix\",\"progPri\":\"Lo\",\"fc\":[255,96]},"
    "{\"out\":\"Aux:1\",\"progPri\":\"Lo\",\"fc\":[122,32]}]}}}";
static const char intensity_drift[] = "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"outInt\":["
    "{\"out\":\"Pix\",\"progPri\":\"Hi\",\"fc\":[200,128]},"
    "{\"out\":\"Aux:1\",\"progPri\":\"Lo\",\"fc\":[55,33]}]}}}";
static int64_t esp_timer_get_time(void) { return fixture_now; }

static int operation_number(void) {
    if (expect_colour) return opens;
    if (opens <= 1) return opens;
    return opens + (expect_diagnostics_only ? 2 : blank || live || expect_status_only || expect_intensity);
}
static esp_err_t (*client_event)(esp_http_client_event_t *);
static void *client_context;

static bool board_ethernet_ch390_link_up(void) { return link; }
static esp_netif_t *esp_netif_get_handle_from_ifkey(const char *key) {
    assert(strcmp(key, "ETH_DEF") == 0);
    return &socket_handle;
}
static esp_err_t esp_netif_get_netif_impl_name(esp_netif_t *interface, char *name) {
    assert(interface == &socket_handle);
    strcpy(name, "en1");
    return ESP_OK;
}
static esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *config) {
    assert(strcmp(config->host, "192.0.2.44") == 0 && config->port == (fixture_http?80:4443));
    assert(config->transport_type == (fixture_http?HTTP_TRANSPORT_OVER_TCP:HTTP_TRANSPORT_OVER_SSL));
    if(fixture_http)assert(!config->cert_pem&&!config->common_name);
    else assert(config->cert_pem==pixlite_ca&&config->common_name&&expected_certificate_name&&!strcmp(config->common_name,expected_certificate_name));
    assert(config->disable_auto_redirect && !config->skip_cert_common_name_check);
    assert(config->max_authorization_retries == -1 && strcmp(config->if_name->ifr_name, "en1") == 0);
    if (++calls == 1) {
        assert(strcmp(config->path, "/ver") == 0 && !config->query && config->method == HTTP_METHOD_GET);
        incoming = fixture_ws ? "{\"resp\":\"version\",\"result\":{\"prodFamily\":1349089331,"
            "\"apiVer\":[{\"maj\":\"v1\",\"min\":[0,9]}],\"operUser\":{\"en\":true,\"authReqd\":false}}}" :
            legacy_power ? legacy_power_version : version_response;
    } else {
        assert(calls == 2 && strcmp(config->path, legacy_power ? "/v1.6/" : "/v1.9/") == 0 && config->method == HTTP_METHOD_POST);
        assert(strncmp(config->query, "user=oper&auth=-_", 17) == 0 && strlen(config->query) == 58);
        incoming = (expect_power || expect_power_identity) && !unsupported_power ? power_identity_response : identity_response;
    }
    client_event = config->event_handler;
    client_context = config->user_data;
    opens = 0;
    closed = true;
    return &socket_handle;
}
static esp_err_t esp_http_client_set_header(esp_http_client_handle_t handle, const char *key, const char *value) {
    assert(handle == &socket_handle);
    assert(calls == 2 && strcmp(key, "Content-Type") == 0 && strcmp(value, "application/json") == 0);
    return ESP_OK;
}
static esp_err_t esp_http_client_open(esp_http_client_handle_t handle, int length) {
    assert(handle == &socket_handle && (calls == 1 ? length == 0 : length > 0));
    if (fail_tls) return ESP_FAIL;
    ++opens;
    if (closed || reconnect) {
        closed = false;
        esp_http_client_event_t event = {.event_id = HTTP_EVENT_ON_CONNECTED, .user_data = client_context};
        assert(client_event(&event) == ESP_OK);
    }
    const int operation = operation_number();
    if (expect_colour && operation == 2) incoming = malformed_colour_layout ? "{\"err\":{\"code\":1}}" :
        changed_colour_layout ? changed_colour_response : colour_layout_response;
    else if (operation == 2) incoming = expect_power ? (legacy_power ? legacy_power_response : power_response) :
        no_card ? no_card_response : catalogue_response;
    if (operation == 3) incoming = status_response;
    if (operation == 4) incoming = expect_statistics ? (expect_power_identity ? power_statistics_response : statistics_response) :
        live && !wrong_readback ? live_ack : playback_ack;
    if (operation == 4 && expire_on_write_open) fixture_now += 900000000;
    if (operation == 5) incoming = blank ? blank_readback : live ? live_readback :
        playlist && !wrong_readback ? playlist_readback : playback_readback;
    if (fixture_action_ack && operation == 4) incoming = fixture_action_ack;
    if (fixture_action_readback && operation == 5) incoming = fixture_action_readback;
    if (expect_colour && operation == 5) incoming = wrong_colour_readback ? playback_readback : colour_readback;
    if (expect_intensity) {
        if (operation == 3) incoming = malformed_intensity ? "{}" : intensity_before;
        if (operation == 4) incoming = "{\"resp\":\"progInt\",\"id\":4}";
        if (operation == 5) incoming = intensity_release ? intensity_released : other_output_changed ? intensity_drift : intensity_set;
    }
    /* Model a complete response already buffered by fetch_headers. */
    complete = true;
    return ESP_OK;
}
static int esp_http_client_write(esp_http_client_handle_t handle, const char *body, int length) {
    assert(handle == &socket_handle && calls == 2 && length == (int)strlen(body));
    const int operation = operation_number();
    if (operation == 1) {
        char expected[224];
        snprintf(expected, sizeof(expected), "{\"req\":\"constantRead\",\"id\":1,\"params\":{\"path\":[\"dev.macAddr\",\"dev.prodFamily\"%s%s]}}",
            expect_power || expect_power_identity ? ",\"dev.prodName\",\"dev.pixPorts\",\"dev.pwrOut\",\"dev.pwrBanksIn\"" : "",
            (expect_power || expect_power_identity) && !legacy_power ? ",\"dev.pwrPixVolts\"" : "");
        assert(strcmp(body, expected) == 0);
    } else if (expect_colour && operation == 2) {
        assert(strcmp(body, "{\"req\":\"configRead\",\"id\":8,\"params\":{\"path\":[\"pix.pixType\",\"pix.colorType\"]}}") == 0);
        ++colour_layout_reads;
    } else if (expect_colour && operation == 4) {
        cJSON *json = cJSON_Parse(body), *params = cJSON_GetObjectItemCaseSensitive(json, "params");
        assert(strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "req")), "modePlayback") == 0);
        assert(cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(json, "id")) == 4);
        assert(strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params, "op")), "Color") == 0);
        assert(strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params, "colorRes")), "8Bit") == 0);
        assert(cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(params, "durMs")) == 0 &&
            cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(params, "fadeMs")) == 0);
        const cJSON *colours = cJSON_GetObjectItemCaseSensitive(params, "color");
        assert(cJSON_GetArraySize(colours) == 5);
        for (unsigned i = 0; i < 5; ++i) assert(cJSON_GetNumberValue(cJSON_GetArrayItem(colours, i)) == i + 1);
        cJSON_Delete(json);
        ++colour_writes;
        if (lose_write) return -1;
    } else if (expect_power) {
        assert(operation == 2 && strcmp(body, "{\"req\":\"statisticRead\",\"id\":7,\"params\":{\"path\":[\"dev.bankVolt\",\"pixPwrOuts\"]}}") == 0);
        ++power_writes;
    } else if (expect_intensity) {
        if (operation == 4) {
            const char *expected = intensity_release
                ? "{\"req\":\"progInt\",\"id\":4,\"params\":{\"item\":[{\"out\":\"Pix\",\"op\":\"Lo\"}]}}"
                : "{\"req\":\"progInt\",\"id\":4,\"params\":{\"item\":[{\"out\":\"Pix\",\"op\":\"HiSet\",\"fc\":128,\"durMs\":0}]}}";
            assert(strcmp(body, expected) == 0);
            ++intensity_writes;
            if (lose_write) return -1;
        } else {
            const char *expected = operation == 3
                ? "{\"req\":\"statusRead\",\"id\":3,\"params\":{\"path\":[\"outInt\"]}}"
                : "{\"req\":\"statusRead\",\"id\":5,\"params\":{\"path\":[\"outInt\"]}}";
            assert((operation == 3 || operation == 5) && strcmp(body, expected) == 0);
        }
    } else if (operation == 2) {
        assert(strcmp(body, "{\"req\":\"fileList\",\"id\":2,\"params\":{\"pattern\":[\"*.scn\",\"*.pl\"]}}") == 0);
        ++catalogue_writes;
    } else if (operation == 3) {
        assert(strcmp(body, "{\"req\":\"statusRead\",\"id\":3}") == 0);
        ++status_writes;
    } else if (operation == 4 && expect_statistics) {
        char expected[320];
        snprintf(expected, sizeof(expected), "{\"req\":\"statisticRead\",\"id\":6,\"params\":{\"path\":["
            "\"net.ipAddr\",\"net.netmask\",\"net.gateway\",\"dev.temp.current\",\"dev.cpu\","
            "\"eth.extp.linkUp\",\"eth.extp.linkSpeed\",\"eth.extp.linkFullDup\"%s]}}",
            expect_power_identity ? ",\"dev.bankVolt\",\"pixPwrOuts\"" : "");
        assert(strcmp(body, expected) == 0);
        ++statistics_writes;
    } else if (operation == 4) {
        const char *expected = blank
            ? "{\"req\":\"modePlayback\",\"id\":4,\"params\":{\"op\":\"Blank\",\"durMs\":0}}"
            : live ? "{\"req\":\"modeLive\",\"id\":4}" : playlist
            ? "{\"req\":\"modePlayback\",\"id\":4,\"params\":{\"op\":\"File\",\"file\":\"Show.pl\",\"cnt\":0}}"
            : "{\"req\":\"modePlayback\",\"id\":4,\"params\":{\"op\":\"File\",\"file\":\"Rainbow.scn\",\"cnt\":1}}";
        assert(strcmp(body, expected) == 0);
        ++playback_writes;
        if (lose_write) return -1;
    } else {
        assert(operation == 5 && strcmp(body, "{\"req\":\"statusRead\",\"id\":5}") == 0);
    }
    return length;
}
static int64_t esp_http_client_fetch_headers(esp_http_client_handle_t handle) {
    if (peer_closes) {
        esp_http_client_event_t event = {.event_id = HTTP_EVENT_ON_HEADER, .user_data = client_context,
            .header_key = "Connection", .header_value = "close"};
        assert(client_event(&event) == ESP_OK);
    }
    return oversized && opens == 2 ? 65537 : (int64_t)strlen(incoming);
}
static esp_err_t esp_http_client_close(esp_http_client_handle_t handle) {
    assert(handle == &socket_handle && !closed);
    closed = true;
    return ESP_OK;
}
static int esp_http_client_get_status_code(esp_http_client_handle_t handle) { return status; }
static bool esp_http_client_is_complete_data_received(esp_http_client_handle_t handle) { return complete; }
static bool esp_http_client_is_chunked_response(esp_http_client_handle_t handle) { return false; }
static int esp_http_client_read(esp_http_client_handle_t handle, char *output, int capacity) {
    ++response_reads;
    const int length = (int)strlen(incoming);
    assert(complete && capacity >= length);
    if (read_hook) {
        memcpy(output, incoming, 16);
        complete = false;
        read_hook();
        return 16;
    }
    if (opens == 3 && incomplete_status) {
        complete = false;
        return -1;
    }
    memcpy(output, incoming, (size_t)length);
    return length;
}
static void esp_http_client_cleanup(esp_http_client_handle_t handle) { assert(handle == &socket_handle); }
static void mbedtls_platform_zeroize(void *value, size_t length) { memset(value, 0, length); }
static int mbedtls_sha256(const unsigned char *text, size_t length, unsigned char *digest, int sha224) {
    assert(length == 8 && memcmp(text, "fixture!", 8) == 0 && sha224 == 0);
    memset(digest, 17, 32);
    return 0;
}
static int mbedtls_base64_encode(unsigned char *encoded, size_t capacity, size_t *length,
                                 const unsigned char *digest, size_t digest_size) {
    assert(digest_size == 32 && digest[0] == 17 && capacity == 45);
    memset(encoded, 'A', 43);
    encoded[0] = '+';
    encoded[1] = '/';
    encoded[43] = '=';
    encoded[44] = 0;
    *length = 44;
    return 0;
}

/* Held ESP-IDF transport for the native, read-only port 80 session. */
typedef int *esp_transport_handle_t;
typedef enum {
    WS_TRANSPORT_OPCODES_TEXT = 1, WS_TRANSPORT_OPCODES_BINARY = 2, WS_TRANSPORT_OPCODES_FIN = 128
} ws_transport_opcodes_t;
typedef struct {
    const char *ws_path;
    bool propagate_control_frames;
} esp_transport_ws_config_t;
static int tcp_handle, ws_handle, ws_opens, ws_closes, ws_destroyed, ws_sent, ws_used;
static const char *ws_reply, *ws_pending_reply;
static bool ws_wrong_mac, ws_oversized, ws_drop, ws_binary, ws_lost_ack, ws_notify;
static const char *ws_readback;
static unsigned ws_output_writes;
static esp_transport_handle_t esp_transport_tcp_init(void)
{
    assert(fixture_ws);
    return &tcp_handle;
}
static void esp_transport_tcp_set_interface_name(esp_transport_handle_t tcp, struct ifreq *wired)
{
    assert(tcp == &tcp_handle && !strcmp(wired->ifr_name, "en1"));
}
static esp_transport_handle_t esp_transport_ws_init(esp_transport_handle_t tcp)
{
    assert(tcp == &tcp_handle);
    return &ws_handle;
}
static esp_err_t esp_transport_ws_set_config(esp_transport_handle_t ws, const esp_transport_ws_config_t *config)
{
    assert(ws == &ws_handle && !strcmp(config->ws_path, "/v1.9?user=oper") && config->propagate_control_frames);
    return ESP_OK;
}
static int esp_transport_connect(esp_transport_handle_t ws, const char *ip, int port, int timeout)
{
    assert(ws == &ws_handle && !strcmp(ip, "192.0.2.44") && port == 80 && timeout == 1500);
    ++ws_opens;
    ws_sent = 0;
    ws_pending_reply = NULL;
    return 0;
}
static int esp_transport_ws_get_upgrade_request_status(esp_transport_handle_t ws)
{
    assert(ws == &ws_handle);
    return 101;
}
static int esp_transport_ws_send_raw(esp_transport_handle_t ws, ws_transport_opcodes_t opcode, const char *body,
    int length, int timeout)
{
    assert(ws == &ws_handle && opcode == (WS_TRANSPORT_OPCODES_TEXT | WS_TRANSPORT_OPCODES_FIN) && timeout == 1500);
    assert(ws_sent == 0 || (!ws_pending_reply && ws_used == (int)strlen(ws_reply)));
    cJSON *request = cJSON_ParseWithLength(body, length);
    const char *name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(request, "req"));
    const int id = (int)cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(request, "id"));
    assert(name);
    if (!ws_sent) {
        assert(!strcmp(name, "constantRead") && id == 1);
        ws_reply = ws_wrong_mac ? "{\"resp\":\"constantRead\",\"id\":1,\"result\":{\"constant\":{\"dev\":"
            "{\"prodFamily\":1349089331,\"macAddr\":\"02ABCDEF0022\"}}}}" : power_identity_response;
    } else if (!strcmp(name, "fileList")) {
        assert(ws_sent == 1 && id == 2);
        ws_reply = catalogue_response;
    } else if (!strcmp(name, "configRead")) {
        assert(ws_sent == 1 && id == 8);
        ws_reply = changed_colour_layout ? changed_colour_response : colour_layout_response;
    } else if (!strcmp(name, "modeLive") || !strcmp(name, "modePlayback")) {
        assert(id == 4);
        if (!strcmp(name, "modeLive")) {
            assert(ws_sent == 2);
            ws_reply = live_ack;
            ws_readback = live_readback;
        } else {
            const cJSON *params = cJSON_GetObjectItemCaseSensitive(request, "params");
            const char *action = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params, "op"));
            assert(action);
            if (!strcmp(action, "File")) {
                assert(ws_sent == 3 && !strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params, "file")), "Rainbow.scn"));
                ws_readback = playback_readback;
            } else if (!strcmp(action, "Blank")) {
                assert(ws_sent == 2);
                ws_readback = blank_readback;
            } else {
                assert(ws_sent == 3 && !strcmp(action, "Color"));
                ws_readback = colour_readback;
            }
            ws_reply = playback_ack;
        }
        ++ws_output_writes;
        if (ws_lost_ack) { cJSON_Delete(request); return -1; }
    } else {
        assert(!strcmp(name, "statusRead") && (id == 3 || id == 5));
        ws_reply = id == 3 ? status_response : ws_readback;
    }
    cJSON_Delete(request);
    if (ws_notify) {
        ws_pending_reply = ws_reply;
        ws_reply = "{\"notify\":\"statusChange\",\"params\":{\"status\":{\"mode\":\"playback\"}}}";
    }
    ++ws_sent;
    ws_used = 0;
    return length;
}
static int esp_transport_read(esp_transport_handle_t ws, char *output, int capacity, int timeout)
{
    assert(ws == &ws_handle && timeout > 0 && timeout <= 1500);
    if (ws_drop && ws_sent == 2) return -1;
    if (ws_pending_reply && ws_used == (int)strlen(ws_reply)) {
        ws_reply = ws_pending_reply;
        ws_pending_reply = NULL;
        ws_used = 0;
    }
    const int length = (int)strlen(ws_reply);
    int count = length - ws_used;
    if (count > 19) count = 19;
    assert(count > 0 && count <= capacity);
    memcpy(output, ws_reply + ws_used, count);
    ws_used += count;
    return count;
}
static ws_transport_opcodes_t esp_transport_ws_get_read_opcode(esp_transport_handle_t ws)
{
    assert(ws == &ws_handle);
    return ws_binary && ws_sent == 2 ? WS_TRANSPORT_OPCODES_BINARY : WS_TRANSPORT_OPCODES_TEXT;
}
static bool esp_transport_ws_get_fin_flag(esp_transport_handle_t ws)
{
    assert(ws == &ws_handle);
    return true;
}
static int esp_transport_ws_get_read_payload_len(esp_transport_handle_t ws)
{
    assert(ws == &ws_handle);
    return ws_oversized && ws_sent == 2 ? 100000 : (int)strlen(ws_reply);
}
static void esp_transport_close(esp_transport_handle_t ws)
{
    assert(ws == &ws_handle);
    ++ws_closes;
}
static void esp_transport_destroy(esp_transport_handle_t transport)
{
    assert(transport == &ws_handle || transport == &tcp_handle);
    ++ws_destroyed;
}

#define ADVATEK_PIXLITE_TRUST 1
#define ADVATEK_PIXLITE_PLAYBACK 1
#include <sys/time.h>
#include <time.h>
static time_t fixture_wall = 1800000000;
static bool reject_clock_write;
static time_t fixture_time(time_t *unused) { assert(unused == NULL); return fixture_wall; }
static int fixture_settimeofday(const struct timeval *value, const void *zone)
{
    assert(zone == NULL && value->tv_usec == 0);
    if (reject_clock_write) return -1;
    fixture_wall = value->tv_sec;
    return 0;
}
#define time fixture_time
#define settimeofday fixture_settimeofday
#include "../main/pixlite_verify.c"
#undef settimeofday
#undef time

static bool allow_playback(void *context)
{
    return authorize && !(revoke_after_version && calls == 1) && !(revoke_on_open && opens == 4) &&
        !(revoke_power_on_open && expect_power && opens == 2);
}

static void release_background_wait(void)
{
    assert(atomic_load(&background_revoked) && atomic_load(&foreground_waiters) == 1);
    atomic_flag_clear(&controller_busy);
    panel_network_release();
    atomic_store(&background_running, false);
    wait_hook = NULL;
}

static void release_and_expire(void)
{
    release_background_wait();
    authorize = false;
}

static void cancel_partial_read(void)
{
    pixlite_pause_background();
    read_hook = NULL;
}

int main(int argc,char **argv)
{
    profile_controller_t controller = {.mac = "02ABCDEF0001", .ip = "192.0.2.44"};
    expected_certificate_name = controller.mac;
    pixlite_inspection_t result = {0};
    const unsigned char password[] = "fixture!";
    if (argc == 2 && !strcmp(argv[1], "native-ws")) {
        fixture_http = fixture_ws = true;
        const pixlite_native_authority_t authority = {.revision = 1, .generation = 1, .authorized = allow_playback};
        pixlite_native_catalogue_t catalogue;
        assert(pixlite_read_native_catalogue(&controller, &authority, &catalogue) == PIXLITE_VERIFY_OK);
        assert(calls == 1 && ws_opens == 1 && ws_sent == 3 && ws_closes == 1 && ws_destroyed == 2);
        assert(catalogue.state == PIXLITE_CATALOGUE_COMPLETE && catalogue.count == 2);
        assert(!strcmp(catalogue.files[0], "Rainbow.scn") && !strcmp(catalogue.files[1], "Show.pl"));
        assert(!strcmp(catalogue.status.mode, "live") && !playback_writes);
        calls = 0;
        ws_wrong_mac = true;
        assert(pixlite_read_native_catalogue(&controller, &authority, &catalogue) == PIXLITE_VERIFY_IDENTITY);
        assert(!catalogue.count && ws_sent == 1);
        calls = 0;
        ws_wrong_mac = false;
        ws_oversized = true;
        assert(pixlite_read_native_catalogue(&controller, &authority, &catalogue) == PIXLITE_VERIFY_OK);
        assert(!catalogue.count && catalogue.state == PIXLITE_CATALOGUE_LIMIT && ws_sent == 2);
        calls = 0;
        ws_oversized = false;
        ws_drop = true;
        assert(pixlite_read_native_catalogue(&controller, &authority, &catalogue) == PIXLITE_VERIFY_TRANSPORT);
        assert(!catalogue.count && ws_sent == 2);
        calls = 0;
        ws_drop = false;
        ws_binary = true;
        assert(pixlite_read_native_catalogue(&controller, &authority, &catalogue) == PIXLITE_VERIFY_TRANSPORT);
        assert(!catalogue.count && ws_sent == 2);
        calls = 0;
        ws_binary = false;
        pixlite_status_t local_status;
        assert(pixlite_read_native_status(&controller, &authority, &local_status) == PIXLITE_VERIFY_OK);
        assert(!strcmp(local_status.mode, "live") && ws_sent == 2);
        assert(!ws_output_writes);
        calls = 0;
        pixlite_colour_layout_t layout;
        assert(pixlite_read_native_colour_layout(&controller, &authority, &layout) == PIXLITE_VERIFY_OK);
        assert(layout.channels == 5 && !strcmp(layout.pixel_type, "WS2811") && ws_sent == 2);
        pixlite_play_request_t output = {.action = PIXLITE_ACTION_COLOUR, .authorized = allow_playback,
            .colour = {.layout = layout, .values = {1, 2, 3, 4, 5}}};
        calls = 0;
        assert(pixlite_play_native_controller(&controller, 1, 1, &output) == PIXLITE_PLAY_VERIFIED);
        assert(ws_output_writes == 1 && ws_sent == 5);
        calls = 0;
        changed_colour_layout = true;
        assert(pixlite_play_native_controller(&controller, 1, 1, &output) == PIXLITE_PLAY_BLOCKED);
        assert(ws_output_writes == 1);
        calls = 0;
        changed_colour_layout = false;
        ws_lost_ack = true;
        assert(pixlite_play_native_controller(&controller, 1, 1, &output) == PIXLITE_PLAY_UNKNOWN);
        assert(ws_output_writes == 2);
        calls = 0;
        ws_lost_ack = false;
        output.action = PIXLITE_ACTION_LIVE;
        assert(pixlite_play_native_controller(&controller, 1, 1, &output) == PIXLITE_PLAY_VERIFIED);
        assert(ws_output_writes == 3 && ws_sent == 4);
        calls = 0;
        output.action = PIXLITE_ACTION_BLANK;
        assert(pixlite_play_native_controller(&controller, 1, 1, &output) == PIXLITE_PLAY_VERIFIED);
        assert(ws_output_writes == 4 && ws_sent == 4);
        calls = 0;
        ws_notify = true;
        output.action = PIXLITE_ACTION_FILE;
        output.file = "Rainbow.scn";
        assert(pixlite_play_native_controller(&controller, 1, 1, &output) == PIXLITE_PLAY_VERIFIED);
        assert(ws_output_writes == 5 && ws_sent == 5);
        // A duplicate address or MAC cannot start even the first row.
        // An invalid standalone row leaves the healthy member available.
        profile_controller_t other = {.mac = "02ABCDEF0002", .ip = "192.0.2.44"};
        pixlite_native_row_t rows[2] = {{.controller=&other,.request=output},
            {.controller=&controller,.request=output}};
        pixlite_play_native_batch(rows,2,1,1);
        assert(ws_output_writes == 5 && rows[0].result == PIXLITE_PLAY_BLOCKED);
        strcpy(other.ip, "192.0.2.45");
        strcpy(other.mac, controller.mac);
        pixlite_play_native_batch(rows,2,1,1);
        assert(ws_output_writes == 5 && rows[1].result == PIXLITE_PLAY_BLOCKED);
        strcpy(other.mac, "02ABCDEF0002");
        rows[0].request.file = NULL;
        calls = 0;
        pixlite_play_native_batch(rows,2,1,1);
        assert(ws_output_writes == 6 && rows[0].result == PIXLITE_PLAY_BLOCKED &&
               rows[1].result == PIXLITE_PLAY_VERIFIED);
        assert(pixlite_settings_reserve());
        pixlite_settings_release();
        static const char mixed[] = "{\"notify\":\"statusChange\",\"resp\":\"statusRead\",\"id\":5}";
        static const char disconnect[] = "{\"notify\":\"disconnect\"}";
        assert(!pixlite_is_ws_notification(mixed, sizeof(mixed) - 1));
        assert(!pixlite_is_ws_notification(disconnect, sizeof(disconnect) - 1));
        assert(ws_closes == ws_opens && ws_destroyed == 2 * ws_opens && !playback_writes);
        puts("Native port 80 WebSocket passed same-session identity, catalogue, unsolicited notifications, frame limits and single-send verified File/Blank/Colour/Live.");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"http")){
        fixture_http=true;
        assert(!pixlite_clock_ready()&&pixlite_api_ready());
        assert(pixlite_verify_controller(&controller,password,8,NULL,&result)==PIXLITE_VERIFY_OK);
        assert(calls==2&&result.catalogue==PIXLITE_CATALOGUE_COMPLETE&&cJSON_GetArraySize(result.files)==3);
        cJSON_Delete(result.files);
        calls = 0;
        peer_closes = true;
        assert(pixlite_verify_controller(&controller, password, 8, NULL, &result) == PIXLITE_VERIFY_OK);
        assert(result.catalogue == PIXLITE_CATALOGUE_UNAVAILABLE && !result.files && !result.status.mode);
        calls = 0;
        const pixlite_play_request_t play = {.action = PIXLITE_ACTION_LIVE, .authorized = allow_playback};
        assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_BLOCKED && !playback_writes);
        puts("HTTP mode uses port 80 without a clock, retains Operator access and same-connection MAC/family/catalogue checks, and never tries HTTPS.");return 0;
    }
    assert(!pixlite_clock_ready());
    assert(pixlite_verify_controller(&controller, password, 8, NULL, &result) == PIXLITE_VERIFY_UNAVAILABLE && calls == 0);
    assert(pixlite_set_clock(0) == ESP_ERR_INVALID_ARG);
    reject_clock_write = true;
    assert(pixlite_set_clock(1800000001) == ESP_FAIL && !pixlite_clock_ready());
    reject_clock_write = false;
    assert(pixlite_set_clock(1800000001) == ESP_OK && pixlite_clock_ready());
    assert(pixlite_set_clock(1800000002) == ESP_OK && fixture_wall == 1800000002);
    assert(pixlite_set_clock(1799999999) == ESP_OK && fixture_wall == 1799999999);
    assert(pixlite_settings_reserve());
    assert(pixlite_set_clock(1800000001) == ESP_ERR_INVALID_STATE && fixture_wall == 1799999999);
    pixlite_settings_release();
    assert(pixlite_set_ntp_clock(1800000001,1)==ESP_ERR_INVALID_STATE);
    assert(pixlite_set_clock(1800000001) == ESP_OK);
    atomic_store(&clock_provisioned, false); /* Simulate boot while the wall clock is retained. */
    reject_clock_write = true;
    assert(pixlite_set_clock(1800000001) == ESP_OK && pixlite_clock_ready());
    assert(pixlite_verify_controller(&controller, password, 8, NULL, &result) == PIXLITE_VERIFY_OK);
    assert(calls == 2 && result.version.minor == 9 && catalogue_writes == 1);
    assert(result.catalogue == PIXLITE_CATALOGUE_COMPLETE && cJSON_GetArraySize(result.files) == 3);
    assert(status_writes == 1 && strcmp(result.status.mode, "live") == 0);
    cJSON_Delete(result.files);
    calls = 0;
    incomplete_status = true;
    assert(pixlite_verify_controller(&controller, password, 8, NULL, &result) == PIXLITE_VERIFY_OK);
    assert(result.catalogue == PIXLITE_CATALOGUE_COMPLETE && result.status.mode == NULL && status_writes == 2);
    cJSON_Delete(result.files);
    incomplete_status = false;
    calls = 0;
    peer_closes = true;
    assert(pixlite_verify_controller(&controller, password, 8, NULL, &result) == PIXLITE_VERIFY_OK);
    assert(result.catalogue == PIXLITE_CATALOGUE_COMPLETE && result.files &&
        catalogue_writes == 3 && status_writes == 3);
    cJSON_Delete(result.files);
    peer_closes = false;
    calls = 0;
    no_card = true;
    assert(pixlite_verify_controller(&controller, password, 8, NULL, &result) == PIXLITE_VERIFY_OK);
    assert(result.catalogue == PIXLITE_CATALOGUE_NO_CARD && result.files == NULL);
    assert(strcmp(result.status.mode, "live") == 0);
    no_card = false;
    calls = 0;
    oversized = true;
    assert(pixlite_verify_controller(&controller, password, 8, NULL, &result) == PIXLITE_VERIFY_OK);
    assert(result.catalogue == PIXLITE_CATALOGUE_LIMIT && result.files == NULL);
    oversized = false;
    calls = 0;
    assert(pixlite_verify_controller(&controller, NULL, 0, NULL, &result) == PIXLITE_VERIFY_PASSWORD && calls == 1);
    calls = 0;
    fail_tls = true;
    assert(pixlite_verify_controller(&controller, password, 8, NULL, &result) == PIXLITE_VERIFY_TRANSPORT && calls == 1);
    calls = 0;
    fail_tls = false;
    status = 302;
    assert(pixlite_verify_controller(&controller, password, 8, NULL, &result) == PIXLITE_VERIFY_TRANSPORT && calls == 1);
    calls = 0;
    status = 200;
    controller.mac[11] = '2';
    assert(pixlite_verify_controller(&controller, password, 8, NULL, &result) == PIXLITE_VERIFY_IDENTITY && calls == 2);
    calls = 0;
    link = false;
    assert(pixlite_verify_controller(&controller, password, 8, NULL, &result) == PIXLITE_VERIFY_UNAVAILABLE && calls == 0);
    link = true;
    controller.mac[11] = '1';
    pixlite_play_request_t play = {.file = "Rainbow.scn", .authorized = allow_playback};
    panel_demo_set(true);
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_BLOCKED);
    assert(pixlite_play_native_controller(&controller, 1, 2, &play) == PIXLITE_PLAY_BLOCKED);
    assert(calls == 0 && playback_writes == 0);
    panel_demo_set(false);
    assert(!atomic_flag_test_and_set(&controller_busy));
    assert(pixlite_verify_controller(&controller, password, 8, NULL, &result) == PIXLITE_VERIFY_UNAVAILABLE);
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_BLOCKED);
    assert(calls == 0 && result.files == NULL && playback_writes == 0);
    atomic_flag_clear(&controller_busy);
    assert(pixlite_play_controller(&controller, NULL, 0, &play) == PIXLITE_PLAY_PASSWORD);
    assert(calls == 1 && playback_writes == 0);
    calls = 0;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_VERIFIED && playback_writes == 1);
    calls = 0;
    play.file = "Late.pl";
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_BLOCKED && playback_writes == 1);
    calls = 0;
    play.file = "Rainbow.scn";
    authorize = false;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_BLOCKED && playback_writes == 1 && calls == 0);
    authorize = true;
    revoke_after_version = true;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_BLOCKED && playback_writes == 1 && calls == 1);
    revoke_after_version = false;
    calls = 0;
    revoke_on_open = true;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_BLOCKED);
    assert(opens == 4 && playback_writes == 1);
    revoke_on_open = false;
    calls = 0;
    lose_write = true;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_UNKNOWN && playback_writes == 2 && opens == 4);
    calls = 0;
    lose_write = false;
    playlist = true;
    play.file = "Show.pl";
    play.loop = true;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_VERIFIED && playback_writes == 3);
    calls = 0;
    wrong_readback = true;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_ACCEPTED && playback_writes == 4);
    calls = 0;
    wrong_readback = false;
    blank = true;
    play.action = PIXLITE_ACTION_BLANK;
    play.file = NULL;
    const int previous_catalogue_reads = catalogue_writes;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_VERIFIED && playback_writes == 5);
    assert(catalogue_writes == previous_catalogue_reads);
    calls = 0;
    blank = false;
    live = true;
    play.action = PIXLITE_ACTION_LIVE;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_VERIFIED && playback_writes == 6);
    assert(catalogue_writes == previous_catalogue_reads);
    calls = 0;
    wrong_readback = true;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_UNKNOWN && opens == 3);
    wrong_readback = false;
    live = playlist = false;
    play.action = PIXLITE_ACTION_FILE;
    play.file = "Rainbow.scn";
    play.loop = false;
    calls = 0;
    assert(pixlite_play_native_controller(&controller, 1, 2, &play) == PIXLITE_PLAY_PASSWORD && calls == 1);
    const pixlite_native_authority_t arm = {.revision = 1, .generation = 2, .authorized = allow_playback};
    const int output_before_arm = playback_writes;
    calls = 0;
    expect_statistics = expect_power_identity = true;
    assert(pixlite_arm_native_controller(&controller, password, 8, &arm, &result) == PIXLITE_VERIFY_OK);
    assert(result.power_read && opens == 4);
    expect_statistics = expect_power_identity = false;
    assert(playback_writes == output_before_arm);
    cJSON_Delete(result.files);
    calls = 0;
    controller.mac[11] = '2';
    assert(pixlite_play_native_controller(&controller, 1, 2, &play) == PIXLITE_PLAY_PASSWORD && calls == 1);
    controller.mac[11] = '1';
    calls = 0;
    assert(pixlite_play_native_controller(&controller, 1, 2, &play) == PIXLITE_PLAY_VERIFIED);
    assert(playback_writes == output_before_arm + 1);
    calls = 0;
    expire_on_write_open = true;
    assert(pixlite_play_native_controller(&controller, 1, 2, &play) == PIXLITE_PLAY_BLOCKED);
    assert(playback_writes == output_before_arm + 1);
    expire_on_write_open = false;
    calls = 0;
    assert(pixlite_play_native_controller(&controller, 1, 2, &play) == PIXLITE_PLAY_PASSWORD && calls == 1);
    calls = 0;
    expect_statistics = expect_power_identity = true;
    assert(pixlite_arm_native_controller(&controller, password, 8, &arm, &result) == PIXLITE_VERIFY_OK);
    expect_statistics = expect_power_identity = false;
    cJSON_Delete(result.files);
    pixlite_prune_native_credentials(2, 2);
    calls = 0;
    assert(pixlite_play_native_controller(&controller, 2, 2, &play) == PIXLITE_PLAY_PASSWORD);
    assert(playback_writes == output_before_arm + 1);
    static pixlite_native_catalogue_t native_catalogue;
    calls = 0;
    assert(pixlite_read_native_catalogue(&controller, &arm, &native_catalogue) == PIXLITE_VERIFY_PASSWORD);
    assert(native_catalogue.count == 0 && native_catalogue.status.mode == NULL);
    calls = 0;
    expect_statistics = expect_power_identity = true;
    assert(pixlite_arm_native_controller(&controller, password, 8, &arm, &result) == PIXLITE_VERIFY_OK);
    expect_statistics = expect_power_identity = false;
    cJSON_Delete(result.files);
    calls = 0;
    expect_power_identity = true;
    assert(pixlite_read_native_catalogue(&controller, &arm, &native_catalogue) == PIXLITE_VERIFY_OK);
    expect_power_identity = false;
    assert(native_catalogue.state == PIXLITE_CATALOGUE_COMPLETE && native_catalogue.count == 2);
    assert(native_catalogue.power.ports == 4 && native_catalogue.power.port_voltage);
    assert(native_catalogue.status.mode && strcmp(native_catalogue.status.mode, "live") == 0);
    assert(strcmp(native_catalogue.files[0], "Rainbow.scn") == 0 && strcmp(native_catalogue.files[1], "Show.pl") == 0);
    assert(native_catalogue.hidden_count == 1 && strcmp(native_catalogue.files[PIXLITE_MAX_MEDIA - 1], "Late.pl") == 0);
    assert(playback_writes == output_before_arm + 1);
    expect_status_only = true;
    no_card = true;
    calls = 0;
    const int catalogue_before_status = catalogue_writes, status_before_status = status_writes;
    pixlite_status_t native_status;
    assert(pixlite_read_native_status(&controller, &arm, &native_status) == PIXLITE_VERIFY_OK);
    assert(opens == 2 && catalogue_writes == catalogue_before_status && status_writes == status_before_status + 1);
    assert(native_status.mode && strcmp(native_status.mode, "live") == 0);
    assert(playback_writes == output_before_arm + 1);
    calls = 0;
    fixture_http = true;
    reconnect = true;
    assert(pixlite_read_native_status(&controller, &arm, &native_status) == PIXLITE_VERIFY_PROTOCOL);
    assert(native_status.mode == NULL && status_writes == status_before_status + 1);
    fixture_http = reconnect = false;
    no_card = false;
    expect_status_only = false;
    expect_statistics = true;
    expect_power_identity = true;
    statistics_writes = 0;
    calls = 0;
    assert(pixlite_verify_controller(&controller, password, 8, &arm, &result) == PIXLITE_VERIFY_OK);
    assert(statistics_writes == 1 && result.statistics.has_cpu && result.statistics.cpu == 0);
    assert(result.power_read && result.power.capability.ports == 4 &&
        result.power.ports[0].current_ma.known && result.power.ports[0].current_ma.value == 0);
    assert(opens == 4 && result.intensity_read && result.intensity.outputs[0].present &&
        result.intensity.outputs[0].programmed_factor == 96 && !result.intensity.outputs[0].high_priority);
    cJSON_Delete(result.files);
    calls = 0;
    opens = 0;
    revoke_on_open = true;
    assert(pixlite_verify_controller(&controller, password, 8, &arm, &result) == PIXLITE_VERIFY_OK);
    assert(statistics_writes == 1 && !result.statistics.has_cpu);
    cJSON_Delete(result.files);
    calls = 0;
    revoke_on_open = false;
    incomplete_status = true;
    assert(pixlite_verify_controller(&controller, password, 8, &arm, &result) == PIXLITE_VERIFY_OK);
    assert(opens == 3 && statistics_writes == 1 && !result.statistics.has_cpu);
    cJSON_Delete(result.files);
    assert(playback_writes == output_before_arm + 1);
    calls = 0;
    incomplete_status = false;
    expect_power_identity = false;
    expect_diagnostics_only = true;
    const int previous_catalogue = catalogue_writes, previous_status = status_writes;
    pixlite_statistics_t diagnostics;
    assert(pixlite_read_native_statistics(&controller, &arm, &diagnostics) == PIXLITE_VERIFY_OK);
    assert(opens == 2 && diagnostics.has_cpu && diagnostics.cpu == 0);
    assert(statistics_writes == 2 && catalogue_writes == previous_catalogue && status_writes == previous_status);
    calls = 0;
    fixture_http = true;
    reconnect = true;
    assert(pixlite_read_native_statistics(&controller, &arm, &diagnostics) == PIXLITE_VERIFY_PROTOCOL);
    assert(!diagnostics.has_cpu && statistics_writes == 2 && playback_writes == output_before_arm + 1);
    fixture_http = reconnect = expect_diagnostics_only = expect_statistics = false;
    expect_power = true;
    calls = 0;
    pixlite_power_t power;
    assert(pixlite_read_native_power(&controller, &arm, &power) == PIXLITE_VERIFY_OK);
    assert(opens == 2 && power_writes == 1 && power.capability.ports == 4 && power.capability.electronic_fuse);
    assert(power.bank_mv[0].known && power.bank_mv[0].value == 12000);
    assert(power.ports[0].current_ma.known && power.ports[0].current_ma.value == 0);
    assert(power.ports[0].voltage_mv.value == 11900 && power.ports[1].fuse == PIXLITE_FUSE_OVERCURRENT);
    assert(!power.ports[3].current_ma.known && power.ports[3].fuse == PIXLITE_FUSE_UNKNOWN);
    calls = 0;
    legacy_power = true;
    assert(pixlite_read_native_power(&controller, &arm, &power) == PIXLITE_VERIFY_OK);
    assert(!power.capability.port_voltage && power.ports[1].fuse == PIXLITE_FUSE_INACTIVE && power_writes == 2);
    calls = 0;
    legacy_power = false;
    unsupported_power = true;
    assert(pixlite_read_native_power(&controller, &arm, &power) == PIXLITE_VERIFY_UNSUPPORTED);
    assert(opens == 1 && power_writes == 2 && !power.capability.ports);
    calls = 0;
    unsupported_power = false;
    fixture_http = true;
    reconnect = true;
    assert(pixlite_read_native_power(&controller, &arm, &power) == PIXLITE_VERIFY_PROTOCOL);
    assert(power_writes == 2 && !power.capability.ports && playback_writes == output_before_arm + 1);
    fixture_http = reconnect = expect_power = false;
    expect_power = revoke_power_on_open = true;
    calls = 0;
    assert(pixlite_read_native_power(&controller, &arm, &power) == PIXLITE_VERIFY_UNAVAILABLE);
    assert(power_writes == 2 && !power.capability.ports);
    expect_power = revoke_power_on_open = false;
    expect_intensity = true;
    calls = 0;
    assert(pixlite_verify_intensity_controller(&controller, password, 8, &arm, &result) == PIXLITE_VERIFY_OK);
    assert(opens == 2 && result.intensity_read && result.intensity.outputs[0].present && !intensity_writes);
    malformed_intensity = true;
    calls = 0;
    assert(pixlite_verify_intensity_controller(&controller, password, 8, &arm, &result) == PIXLITE_VERIFY_PROTOCOL);
    assert(!result.intensity_read && opens == 2 && !intensity_writes);
    malformed_intensity = false;
    calls = 0;
    pixlite_intensity_t intensity;
    assert(pixlite_read_native_intensity(&controller, &arm, &intensity) == PIXLITE_VERIFY_OK);
    assert(opens == 2 && intensity.outputs[0].programmed_factor == 96 && intensity.outputs[0].high_priority);
    assert(intensity.outputs[1].present && !intensity.outputs[2].present && !intensity_writes);
    pixlite_play_request_t intensity_action = {.action = PIXLITE_ACTION_INTENSITY_SET, .intensity_percent = 50,
        .authorized = arm.authorized, .context = arm.context};
    calls = 0;
    assert(pixlite_play_native_controller(&controller, arm.revision, arm.generation, &intensity_action) == PIXLITE_PLAY_VERIFIED);
    assert(opens == 4 && intensity_writes == 1);
    calls = 0;
    other_output_changed = true;
    assert(pixlite_play_native_controller(&controller, arm.revision, arm.generation, &intensity_action) == PIXLITE_PLAY_ACCEPTED);
    assert(intensity_writes == 2);
    calls = 0;
    intensity_release = true;
    intensity_action.action = PIXLITE_ACTION_INTENSITY_RELEASE;
    assert(pixlite_play_native_controller(&controller, arm.revision, arm.generation, &intensity_action) == PIXLITE_PLAY_VERIFIED);
    assert(intensity_writes == 3);
    calls = 0;
    intensity_action.intensity_output = 2;
    assert(pixlite_play_native_controller(&controller, arm.revision, arm.generation, &intensity_action) == PIXLITE_PLAY_BLOCKED);
    assert(intensity_writes == 3 && opens == 2);
    calls = 0;
    intensity_action.intensity_output = 0;
    lose_write = true;
    assert(pixlite_play_native_controller(&controller, arm.revision, arm.generation, &intensity_action) == PIXLITE_PLAY_UNKNOWN);
    assert(intensity_writes == 4 && opens == 3 && playback_writes == output_before_arm + 1);
    lose_write = expect_intensity = false;
    expect_status_only = true;
    calls = 0;
    const unsigned outputs_before_background = playback_writes + intensity_writes;
    pixlite_native_authority_t background = arm;
    background.background = true;
    assert(panel_network_reserve());
    assert(pixlite_read_native_status(&controller, &background, &native_status) == PIXLITE_VERIFY_BUSY && calls == 0);
    assert(!pixlite_background_active());
    panel_network_release();
    assert(pixlite_read_native_status(&controller, &background, &native_status) == PIXLITE_VERIFY_OK);
    assert(native_status.mode && !pixlite_background_active() && panel_network_reserve());
    panel_network_release();
    calls = 0;
    const unsigned reads_before = response_reads;
    read_hook = cancel_partial_read;
    assert(pixlite_read_native_status(&controller, &background, &native_status) == PIXLITE_VERIFY_BUSY);
    assert(calls == 1 && response_reads == reads_before + 1 && !native_status.mode);
    assert(!pixlite_background_active() && panel_network_reserve());
    panel_network_release();

    calls = 0;
    assert(!atomic_flag_test_and_set(&controller_busy) && panel_network_reserve());
    atomic_store(&background_running, true);
    wait_hook = release_background_wait;
    assert(pixlite_read_native_status(&controller, &arm, &native_status) == PIXLITE_VERIFY_OK);
    assert(wait_hook == NULL && native_status.mode && !pixlite_background_active());
    calls = 0;
    assert(!atomic_flag_test_and_set(&controller_busy) && panel_network_reserve());
    atomic_store(&background_running, true);
    wait_hook = release_and_expire;
    assert(pixlite_read_native_status(&controller, &arm, &native_status) == PIXLITE_VERIFY_UNAVAILABLE);
    assert(calls == 0 && !native_status.mode && !atomic_load(&foreground_waiters));
    authorize = true;
    assert(!atomic_flag_test_and_set(&controller_busy) && panel_network_reserve());
    atomic_store(&background_running, true);
    const int64_t waited_at = fixture_now;
    assert(pixlite_read_native_status(&controller, &arm, &native_status) == PIXLITE_VERIFY_UNAVAILABLE);
    assert(calls == 0 && fixture_now - waited_at == 2000000 && !atomic_load(&foreground_waiters));
    atomic_flag_clear(&controller_busy);
    atomic_store(&background_running, false);
    panel_network_release();
    assert(outputs_before_background == playback_writes + intensity_writes);
    expect_status_only = false;
    expect_colour = true;
    calls = 0;
    assert(pixlite_verify_colour_controller(&controller, password, 8, &arm, &result) == PIXLITE_VERIFY_OK);
    assert(result.colour_read && result.colour_layout.channels == 5 && opens == 2 && !colour_writes);
    calls = 0; malformed_colour_layout = true;
    assert(pixlite_verify_colour_controller(&controller, password, 8, &arm, &result) == PIXLITE_VERIFY_PROTOCOL);
    assert(!result.colour_read && opens == 2 && !colour_writes);
    calls = 0; malformed_colour_layout = false;
    pixlite_colour_layout_t colour_layout;
    assert(pixlite_read_native_colour_layout(&controller, &arm, &colour_layout) == PIXLITE_VERIFY_OK);
    assert(colour_layout.channels == 5 && strcmp(colour_layout.pixel_type, "WS2811") == 0 && opens == 2 && !colour_writes);
    pixlite_play_request_t colour_action = {.action = PIXLITE_ACTION_COLOUR, .authorized = arm.authorized, .context = arm.context,
        .colour = {.layout = colour_layout, .values = {1, 2, 3, 4, 5}}};
    calls = 0;
    assert(pixlite_play_native_controller(&controller, arm.revision, arm.generation, &colour_action) == PIXLITE_PLAY_VERIFIED);
    assert(colour_writes == 1 && opens == 5);
    calls = 0; changed_colour_layout = true;
    assert(pixlite_play_native_controller(&controller, arm.revision, arm.generation, &colour_action) == PIXLITE_PLAY_BLOCKED);
    assert(colour_writes == 1 && opens == 3);
    calls = 0; changed_colour_layout = false; malformed_colour_layout = true;
    assert(pixlite_play_native_controller(&controller, arm.revision, arm.generation, &colour_action) == PIXLITE_PLAY_BLOCKED);
    assert(colour_writes == 1 && opens == 2);
    calls = 0; malformed_colour_layout = false; revoke_on_open = true;
    assert(pixlite_play_native_controller(&controller, arm.revision, arm.generation, &colour_action) == PIXLITE_PLAY_BLOCKED);
    assert(colour_writes == 1);
    calls = 0; revoke_on_open = false; wrong_colour_readback = true;
    assert(pixlite_play_native_controller(&controller, arm.revision, arm.generation, &colour_action) == PIXLITE_PLAY_ACCEPTED);
    assert(colour_writes == 2 && opens == 5);
    calls = 0; wrong_colour_readback = false; lose_write = true;
    assert(pixlite_play_native_controller(&controller, arm.revision, arm.generation, &colour_action) == PIXLITE_PLAY_UNKNOWN);
    assert(colour_writes == 3 && opens == 4);
    calls = 0; lose_write = false; colour_action.colour.values[4] = 256;
    assert(pixlite_play_native_controller(&controller, arm.revision, arm.generation, &colour_action) == PIXLITE_PLAY_BLOCKED);
    assert(!calls && colour_writes == 3);
    assert(outputs_before_background == playback_writes + intensity_writes);
    expect_colour = false;
    const int writes_before_missing = playback_writes;
    play.file = "Absent.scn";
    calls = 0;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_MEDIA_NOT_IN_CATALOGUE);
    no_card = true;
    calls = 0;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_BLOCKED);
    assert(playback_writes == writes_before_missing);
    no_card = false;

    play.file = "Rainbow.scn";
    fixture_action_readback = "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"mode\":\"playback\","
        "\"params\":{\"op\":\"File\",\"file\":\"Rainbow.scn\"},\"state\":{\"err\":{\"code\":16,\"msg\":\"File not found\"}}}}}";
    calls = 0;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_MEDIA_MISSING);
    assert(playback_writes == writes_before_missing + 1 && opens == 5);

    playlist = true;
    play.file = "Show.pl";
    play.loop = true;
    fixture_action_readback = "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"mode\":\"playback\","
        "\"params\":{\"op\":\"File\",\"file\":\"Show.pl\"},"
        "\"state\":{\"op\":\"File\",\"file\":\"Rainbow.scn\",\"err\":{\"code\":16,\"msg\":\"File not found\"}}}}}";
    calls = 0;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_PLAYLIST_SCENE_MISSING);
    assert(playback_writes == writes_before_missing + 2 && opens == 5);

    fixture_action_readback = "{\"resp\":\"statusRead\",\"id\":5,\"result\":{\"status\":{\"mode\":\"playback\","
        "\"params\":{\"op\":\"File\"}}}}";
    calls = 0;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_ACCEPTED);
    assert(playback_writes == writes_before_missing + 3 && opens == 5);

    fixture_action_ack = "{\"resp\":\"modePlayback\",\"id\":4,\"err\":{\"code\":16,\"msg\":\"File not found\"}}";
    calls = 0;
    assert(pixlite_play_controller(&controller, password, 8, &play) == PIXLITE_PLAY_MEDIA_MISSING);
    assert(playback_writes == writes_before_missing + 4 && opens == 4);
    puts("File not found is distinguished from no card, a missing playlist entry, and incomplete readback without retry.");
    puts("Native colour verifies the current pixel layout before one write, rejects changes and preserves uncertain outcomes without retry.");
    puts("PixLite verification, intensity, background cancellation and foreground priority passed with synthetic TLS and HTTP replies.");
}
