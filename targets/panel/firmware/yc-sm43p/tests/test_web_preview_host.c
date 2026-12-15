#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "esp_err.h"

#ifdef __TINYC__
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
static char *strtok_r(char *text, const char *delimiters, char **saved)
{
    char *start = text ? text : *saved;
    start += strspn(start, delimiters);
    if (!*start) { *saved = start; return NULL; }
    char *end = start + strcspn(start, delimiters);
    *saved = *end ? end + 1 : end;
    if (*end) *end = 0;
    return start;
}
#endif

typedef void *httpd_handle_t;
#define FIXTURE_SERVER ((void *)(uintptr_t)42)
typedef struct { const char *uri, *encoding, *status; size_t sent; } httpd_req_t;
typedef struct { unsigned server_port, stack_size, max_open_sockets, max_uri_handlers, recv_wait_timeout, send_wait_timeout;
    bool lru_purge_enable; void *uri_match_fn; } httpd_config_t;
typedef struct { const char *uri; unsigned method; esp_err_t (*handler)(httpd_req_t *); } httpd_uri_t;
enum { HTTP_GET, HTTPD_404_NOT_FOUND = 404 };
#define HTTPD_DEFAULT_CONFIG() ((httpd_config_t){.server_port = 80})
static char wildcard;
#define httpd_uri_match_wildcard (&wildcard)

static unsigned starts, stops, profile_routes, asset_routes;
static esp_err_t auth_result, start_result, profile_result, asset_result;
static httpd_config_t captured;
static esp_err_t profile_auth_start(void) { return auth_result; }
static esp_err_t httpd_start(httpd_handle_t *server, const httpd_config_t *config)
{
    ++starts; captured = *config; *server = start_result == ESP_OK ? FIXTURE_SERVER : NULL; return start_result;
}
static esp_err_t httpd_stop(httpd_handle_t server) { assert(server == FIXTURE_SERVER); ++stops; return ESP_OK; }
esp_err_t profile_web_register(httpd_handle_t server) { assert(server == FIXTURE_SERVER); ++profile_routes; return profile_result; }
static esp_err_t httpd_register_uri_handler(httpd_handle_t server, const httpd_uri_t *route)
{
    assert(server == FIXTURE_SERVER && profile_routes > asset_routes && !strcmp(route->uri, "/*") && route->method == HTTP_GET);
    ++asset_routes; return asset_result;
}
static esp_err_t httpd_req_get_hdr_value_str(httpd_req_t *request, const char *name, char *out, size_t capacity)
{
    assert(!strcmp(name, "Accept-Encoding"));
    if (!request->encoding || strlen(request->encoding) >= capacity) return ESP_FAIL;
    strcpy(out, request->encoding); return ESP_OK;
}
static esp_err_t httpd_resp_set_hdr(httpd_req_t *request, const char *name, const char *value) { return ESP_OK; }
static esp_err_t httpd_resp_set_status(httpd_req_t *request, const char *status) { request->status = status; return ESP_OK; }
static esp_err_t httpd_resp_set_type(httpd_req_t *request, const char *type) { return ESP_OK; }
static esp_err_t httpd_resp_sendstr(httpd_req_t *request, const char *text) { request->sent = strlen(text); return ESP_OK; }
static esp_err_t httpd_resp_send(httpd_req_t *request, const char *bytes, size_t length) { request->sent = length; return ESP_OK; }
static esp_err_t httpd_resp_send_err(httpd_req_t *request, int status, const char *text) { assert(status == 404); return ESP_FAIL; }
#define ADVATEK_PIXLITE_TRUST 1
#define ADVATEK_OTA_WEB_BENCH 1
#include "../main/web_preview.c"

int main(void)
{
    auth_result = ESP_FAIL;
    assert(web_preview_start() == ESP_FAIL && !starts && !stops);
    auth_result = ESP_OK; start_result = ESP_FAIL;
    assert(web_preview_start() == ESP_FAIL && starts == 1 && !stops && !profile_routes);
    start_result = ESP_OK; profile_result = ESP_FAIL;
    assert(web_preview_start() == ESP_FAIL && starts == 2 && stops == 1 && profile_routes == 1 && !asset_routes);
    profile_result = ESP_OK; asset_result = ESP_FAIL;
    assert(web_preview_start() == ESP_FAIL && starts == 3 && stops == 2 && asset_routes == 1);
    asset_result = ESP_OK;
    assert(web_preview_start() == ESP_OK && starts == 4 && stops == 2 && asset_routes == 2);
    assert(captured.server_port == 80 && captured.stack_size == 10240 && captured.max_open_sockets == 3 && captured.max_uri_handlers == 30 &&
        captured.lru_purge_enable && captured.recv_wait_timeout == 3 && captured.send_wait_timeout == 3);
    httpd_req_t request = {.uri = "/?fixture", .encoding = "br, gzip;q=1"};
    assert(send_asset(&request) == ESP_OK && request.sent == 3);
    request.encoding = "gzip;q=0"; request.sent = 0;
    assert(send_asset(&request) == ESP_OK && !strcmp(request.status, "406 Not Acceptable"));
    request.uri = "/not-present";
    assert(send_asset(&request) == ESP_FAIL);
    puts("HTTP-only port 80 startup, authenticated route registration, failure cleanup and gzip asset admission passed.");
}
