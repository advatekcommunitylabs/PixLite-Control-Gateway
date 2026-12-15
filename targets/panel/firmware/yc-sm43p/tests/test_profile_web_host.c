#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "esp_err.h"
#include "../main/pixlite_verify.h"
#include "../main/profile_auth.h"
#include "../main/panel_services.h"
static panel_services_t fixture_services={.revision=1,.http=true,.ntp_server="pool.ntp.org"};
bool panel_services_available(void) {return true;}
bool panel_services_http(void) {return fixture_services.http;}
bool panel_services_read(panel_services_t *settings) {*settings=fixture_services;return true;}
esp_err_t panel_services_save(const panel_services_t *settings) {
    if(!panel_services_valid(settings)||settings->revision!=fixture_services.revision)return ESP_ERR_INVALID_STATE;
    fixture_services=*settings;++fixture_services.revision;return ESP_OK;
}
const char *panel_time_status(void) {return fixture_services.ntp_enabled?"waiting":"off";}
bool pixlite_https_supported(void) {return true;}
#include "../main/panel_logo.h"
#include "logo_fixture.h"
static uint8_t fixture_logo[PANEL_LOGO_BYTES] = {80,76,71,1};
static size_t fixture_logo_size=16;
static unsigned logo_saves;
uint32_t panel_profile_interface_accent(void){return 0x3564C8;}
esp_err_t panel_logo_read(uint8_t *out,size_t *size){assert(*size>=fixture_logo_size);memcpy(out,fixture_logo,fixture_logo_size);*size=fixture_logo_size;return ESP_OK;}
esp_err_t panel_logo_save(const uint8_t *record,size_t size){if(panel_logo_record_revision(record)!=panel_logo_record_revision(fixture_logo))return ESP_ERR_INVALID_VERSION;memcpy(fixture_logo,record,size);++fixture_logo[4];fixture_logo_size=size;++logo_saves;return ESP_OK;}
#include "../main/panel_network.h"
#include "../main/panel_network_web.h"
#include "../main/adar_control.h"
static adar_policy_t fixture_adar_policy = {.name = "Advatek Touch Panel", .epoch = 1};
esp_err_t adar_policy_load(adar_policy_t *value) { *value = fixture_adar_policy; return ESP_OK; }
esp_err_t adar_policy_store(const adar_policy_t *before, const adar_policy_t *after, bool *uncertain)
{ *uncertain = false; if (before->epoch != fixture_adar_policy.epoch) return ESP_ERR_INVALID_STATE; fixture_adar_policy = *after; return ESP_OK; }

#ifdef __TINYC__
static size_t strnlen(const char *text, size_t limit)
{
    size_t size = 0;
    while (size < limit && text[size]) ++size;
    return size;
}
#endif

typedef enum { STABLE, ROTATE, EDIT, EXPIRE, EXPIRE_CONTROLLER } change_t;
typedef struct {
    const char *body, *type, *status;
    const char *stage_token;
    const char *host_value, *origin_value;
    void *user_ctx;
    size_t content_len, offset;
    change_t during_body;
    bool arm_native, wrong_origin, encoded, colour_layout, intensity_read, send_fails, no_auth;
    char response[8192], staged_release[11];
} httpd_req_t;
typedef int httpd_handle_t;
typedef struct {
    const uint8_t *servercert, *prvtkey_pem;
    size_t servercert_len, prvtkey_len;
} httpd_ssl_config_t;
typedef struct {
    const char *uri;
    int method;
    esp_err_t (*handler)(httpd_req_t *);
    void *user_ctx;
} httpd_uri_t;
enum { HTTP_GET, HTTP_PUT, HTTP_POST };
typedef struct { unsigned address, type, subtype; } esp_partition_t;
enum { ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0 = 0x10, ESP_PARTITION_SUBTYPE_APP_OTA_1 };
typedef enum { ESP_OTA_IMG_VALID, ESP_OTA_IMG_PENDING_VERIFY } esp_ota_img_states_t;
typedef struct { uint32_t addr; } fixture_ipv4_t;
typedef struct { fixture_ipv4_t ip, netmask, gw; } esp_netif_ip_info_t;
typedef struct { int unused; } esp_netif_t;
typedef enum { ESP_NETIF_DHCP_INIT, ESP_NETIF_DHCP_STARTED, ESP_NETIF_DHCP_STOPPED } esp_netif_dhcp_status_t;
#define IPSTR "%u.%u.%u.%u"
#define IP2STR(ip) ((ip)->addr >> 24), (((ip)->addr >> 16) & 255U), (((ip)->addr >> 8) & 255U), ((ip)->addr & 255U)

static bool fixture_network_link = true;
static bool fixture_numeric_origin, fixture_network_changes;
static esp_netif_dhcp_status_t fixture_dhcp = ESP_NETIF_DHCP_STARTED;
static esp_netif_ip_info_t fixture_network_address = {.ip = {0xc000022c}, .netmask = {0xffffff00}};
static esp_netif_t fixture_network_interface;
static bool board_ethernet_ch390_link_up(void) { return fixture_network_link; }
static esp_netif_t *esp_netif_get_handle_from_ifkey(const char *key)
{
    assert(strcmp(key, "ETH_DEF") == 0);
    return &fixture_network_interface;
}
static esp_err_t esp_netif_get_ip_info(esp_netif_t *interface, esp_netif_ip_info_t *info)
{
    assert(interface == &fixture_network_interface);
    *info = fixture_network_address;
    return ESP_OK;
}
static esp_err_t esp_netif_dhcpc_get_status(esp_netif_t *interface, esp_netif_dhcp_status_t *mode)
{
    assert(interface == &fixture_network_interface);
    *mode = fixture_dhcp;
    return ESP_OK;
}

static unsigned generation, saves, rotations, inspections, output_writes;
static unsigned arms;
static unsigned ota_stages, ota_activations;
static const esp_partition_t fixture_running = {0x20000, ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0};
static const esp_partition_t fixture_next_boot = {0x520000, ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1};
static const esp_partition_t *esp_ota_get_running_partition(void) { return &fixture_running; }
static const esp_partition_t *esp_ota_get_boot_partition(void) { return ota_activations ? &fixture_next_boot : &fixture_running; }
static esp_err_t esp_ota_get_state_partition(const esp_partition_t *partition, esp_ota_img_states_t *state)
{
    assert(partition == &fixture_running);
    *state = ESP_OTA_IMG_VALID;
    return ESP_OK;
}
static uint32_t revision;
static profile_operator_policy_t lock_policy;
static int64_t now;
static bool background_active, background_releases;
static unsigned background_pauses, background_waits;
static const char fixture_origin[] = "https://panel.invalid";
const char profile_html[] asm("_binary_profile_html_start") = "fixture html";
const char profile_js[] asm("_binary_profile_js_start") = "fixture javascript";

static int64_t esp_timer_get_time(void) { return now; }
#define pdMS_TO_TICKS(ms) (ms)
static void vTaskDelay(unsigned ms) {
    now += (int64_t)ms * 1000;
    ++background_waits;
    if (background_releases) {
        panel_network_release();
        background_active = background_releases = false;
    }
}
static void mbedtls_platform_zeroize(void *data, size_t length) { memset(data, 0, length); }
static int mbedtls_base64_decode(unsigned char *data, size_t capacity, size_t *length,
                                 const unsigned char *encoded, size_t encoded_length)
{
    assert(encoded_length == 7 && memcmp(encoded, "fixture", 7) == 0 && capacity >= 12);
    memcpy(data, "admin:314159", 12);
    *length = 12;
    return 0;
}
static esp_err_t httpd_req_get_hdr_value_str(httpd_req_t *request, const char *key, char *out, size_t size)
{
    char address[16], origin[24];
    snprintf(address, sizeof(address), IPSTR, IP2STR(&fixture_network_address.ip));
    snprintf(origin, sizeof(origin), "http://%s", address);
    const char *value = strcmp(key, "Origin") == 0 ? (request->origin_value ? request->origin_value : request->wrong_origin ? "http://wrong.invalid" : origin) :
        strcmp(key, "Host") == 0 ? (request->host_value ? request->host_value : address) :
        strcmp(key, "Authorization") == 0 ? (request->no_auth ? NULL : "Basic fixture") :
        strcmp(key, "X-Advatek-Profile") == 0 ? "1" :
        strcmp(key, "Content-Type") == 0 ? request->type :
        strcmp(key, "X-Advatek-Native-Playback") == 0 ? (request->arm_native ? "1" : NULL) :
        strcmp(key, "X-Advatek-Colour-Layout") == 0 ? (request->colour_layout ? "1" : NULL) :
        strcmp(key, "X-Advatek-Intensity") == 0 ? (request->intensity_read ? "1" : NULL) :
        strcmp(key, "X-Advatek-Controller") == 0 ? "02ABCDEF0001" :
        strcmp(key, "X-Advatek-Revision") == 0 ? "7" :
        strcmp(key, "X-Advatek-Stage") == 0 ? request->stage_token : NULL;
    if (!value || strlen(value) >= size) return ESP_FAIL;
    strcpy(out, value);
    return ESP_OK;
}
static size_t httpd_req_get_hdr_value_len(httpd_req_t *request, const char *key)
{ return request->encoded && strcmp(key, "Content-Encoding") == 0 ? 4 : 0; }
static void esp_fill_random(void *data, size_t size) { memset(data, ota_stages, size); }
static int httpd_req_recv(httpd_req_t *request, char *out, size_t capacity)
{
    if (request->offset == 0) {
        if (request->during_body == ROTATE) ++generation;
        if (request->during_body == EDIT) ++revision;
        if (request->during_body == EXPIRE) now += 10000000;
        if (request->during_body == EXPIRE_CONTROLLER) now += PIXLITE_FOREGROUND_TIMEOUT_US;
    }
    size_t count = capacity > 13 ? 13 : capacity;
    assert(count > 0 && count <= request->content_len - request->offset);
    memcpy(out, request->body + request->offset, count);
    request->offset += count;
    return (int)count;
}
static void httpd_resp_set_status(httpd_req_t *request, const char *status) { request->status = status; }
static void httpd_resp_set_type(httpd_req_t *request, const char *type) { (void)request; (void)type; }
static esp_err_t httpd_resp_set_hdr(httpd_req_t *request, const char *key, const char *value)
{
    if (strcmp(key, "X-Advatek-Release") == 0) {
        assert(strlen(value) < sizeof(request->staged_release));
        strcpy(request->staged_release, value);
    }
    return ESP_OK;
}
static esp_err_t httpd_resp_send(httpd_req_t *request,const char *data,size_t size) {assert(size<sizeof(request->response));memcpy(request->response,data,size);return request->send_fails?ESP_FAIL:ESP_OK;}
static esp_err_t httpd_resp_sendstr(httpd_req_t *request, const char *body)
{
    assert(strlen(body) < sizeof(request->response));
    strcpy(request->response, body);
    if (!strcmp(request->status, "202 Accepted") && strstr(body, "token")) {
        panel_network_web_command_t command;
        assert(!panel_network_web_take((uint64_t)now / 1000, &command));
    }
    return request->send_fails ? ESP_FAIL : ESP_OK;
}
static esp_err_t httpd_register_uri_handler(httpd_handle_t server, const httpd_uri_t *route)
{ (void)server; (void)route; return ESP_OK; }

#define ADVATEK_OTA_WEB_BENCH 1
#define ADVATEK_OTA_RELEASE 2
#define ADVATEK_PIXLITE_TRUST 1
#include "../main/profile_web.c"

esp_err_t panel_network_load(panel_network_settings_t *settings)
{
    if (fixture_network_changes) panel_ethernet_publish(PANEL_ETHERNET_CHANGING);
    *settings = (panel_network_settings_t){.address = 0xc000020a, .mask = 0xffffff00, .gateway = 0xc0000201};
    return ESP_OK;
}

static bool last_action_available, change_during_snapshot, group_action_available;
static bool observations_available;
bool panel_read_observations(uint32_t saved_revision, unsigned saved_generation, panel_observer_snapshot_t *snapshot)
{
    assert(saved_revision == revision && saved_generation == generation);
    if (!observations_available) return false;
    *snapshot = (panel_observer_snapshot_t){.count = 2};
    strcpy(snapshot->controllers[0].mac, "02ABCDEF0001");
    snapshot->controllers[0].phase = PANEL_CONNECTION_ONLINE;
    strcpy(snapshot->controllers[1].mac, "02ABCDEF0002");
    snapshot->controllers[1].phase = PANEL_CONNECTION_OFFLINE;
    snapshot->controllers[1].blocked = true;
    snapshot->missing_cues[47] = true;
    snapshot->playing_slots = UINT64_C(1) << 42;
    if (change_during_snapshot) ++generation;
    return true;
}
bool panel_read_last_action(uint32_t saved_revision, unsigned saved_generation, panel_last_action_t *snapshot)
{
    assert(saved_revision == revision && saved_generation == generation);
    if (!last_action_available) return false;
    *snapshot = (panel_last_action_t){.message = "Playback outcome unknown. Check controller.",
        .controller = {.model = "PixLite A4-S Mk3", .ip = "192.0.2.44"},
        .binding = {.file = "Evening.pl", .mode = PROFILE_CUE_FILE_LOOP}, .action = PIXLITE_ACTION_FILE};
    if (group_action_available) {
        snapshot->group_count=16; strcpy(snapshot->group_name,"Lobby");
        for (unsigned member=0; member<16; ++member) {
            snapshot->members[member]=(panel_group_member_t){.controller={.model="PixLite Mk3",.ip="192.0.2.44"},
                .binding={.file="Lobby.scn"},.result=member ? PIXLITE_PLAY_BLOCKED : PIXLITE_PLAY_UNKNOWN};
            if (member == 1) snapshot->members[member].result = PIXLITE_PLAY_MEDIA_NOT_IN_CATALOGUE;
            if (member == 2) snapshot->members[member].result = PIXLITE_PLAY_PLAYLIST_SCENE_MISSING;
            snprintf(snapshot->members[member].controller.mac,13,"02ABCDEF%04u",member+1);
        }
    }
    if (change_during_snapshot) ++generation;
    return true;
}

ota_stream_result_t ota_slot_stage(size_t size, void *context, bool (*authorized)(void *),
    int (*read)(void *, uint8_t *, size_t), ota_slot_image_t *staged)
{
    ++ota_stages;
    assert(size == 8192 && authorized(context));
    uint8_t buffer[64];
    for (size_t offset = 0; offset < size;) {
        if (!authorized(context)) return OTA_STREAM_UNAUTHORIZED;
        const size_t capacity = size - offset < sizeof(buffer) ? size - offset : sizeof(buffer);
        const int count = read(context, buffer, capacity);
        if (count <= 0) return OTA_STREAM_READ;
        offset += count;
    }
    *staged = (ota_slot_image_t){.size = size, .address = 0x520000, .release = 3};
    return OTA_STREAM_OK;
}

void ota_slot_discard(ota_slot_image_t *staged) { *staged = (ota_slot_image_t){0}; }
unsigned ota_release_profile_ceiling(void) { return 2; }

esp_err_t ota_slot_activate(const ota_slot_image_t *staged, void *context, bool (*authorized)(void *))
{
    assert(staged->release == 3 && staged->size == 8192 && authorized(context));
    ++ota_activations;
    return ESP_OK;
}

const profile_identity_t *profile_identity_get(void)
{
    static const profile_identity_t identity = {.origin = fixture_origin};
    static const profile_identity_t numeric = {.origin = "https://192.0.2.10"};
    return fixture_numeric_origin ? &numeric : &identity;
}
profile_auth_result_t profile_auth_attempt(const unsigned char *code, size_t length, unsigned *accepted_generation)
{
    assert(length == 6 && memcmp(code, "314159", 6) == 0);
    if (accepted_generation) *accepted_generation = generation;
    return PROFILE_AUTH_ACCEPTED;
}
unsigned profile_auth_generation(void) { return generation; }
esp_err_t profile_auth_apply(unsigned accepted, esp_err_t (*action)(void *), void *context)
{ return accepted == generation ? action(context) : ESP_ERR_INVALID_STATE; }
esp_err_t profile_auth_change(unsigned accepted, const char *code, size_t length)
{
    if (accepted != generation) return ESP_ERR_INVALID_STATE;
    assert(length == 6 && memcmp(code, "271828", 6) == 0);
    ++generation;
    ++rotations;
    return ESP_OK;
}
profile_operator_policy_t profile_operator_policy(void) { return lock_policy; }
esp_err_t profile_operator_configure(unsigned accepted, unsigned expected, bool enabled, unsigned seconds,
                                     const unsigned char *code, size_t length)
{
    if (accepted != generation || expected != lock_policy.generation) return ESP_ERR_INVALID_STATE;
    assert(enabled && seconds == 30 && length == 4 && memcmp(code, "9876", 4) == 0);
    lock_policy = (profile_operator_policy_t){expected + 1, seconds, enabled};
    return ESP_OK;
}
void panel_profile_snapshot(panel_profile_t *profile)
{
    *profile = (panel_profile_t){.revision = revision, .controller_count = 1,
        .controllers = {{.mac = "02ABCDEF0001", .ip = "192.0.2.44", .model = "Fixture PixLite"}}};
}
uint32_t panel_profile_revision(void) { return revision; }
esp_err_t panel_profile_save(panel_profile_t *profile)
{
    if (profile->revision != revision) return ESP_ERR_INVALID_VERSION;
    assert(profile->brightness == 64 && !profile->power_page_enabled);
    ++saves;
    profile->revision = ++revision;
    return ESP_OK;
}
esp_err_t adar_discover_pixlites(cJSON **devices) { (void)devices; return ESP_FAIL; }
bool pixlite_playback_enabled(void) { return true; }
void pixlite_pause_background(void) { ++background_pauses; }
bool pixlite_background_active(void) { return background_active; }
static bool controller_reserved;
bool pixlite_settings_reserve(void)
{
    if (controller_reserved) return false;
    controller_reserved = true;
    return true;
}
void pixlite_settings_release(void) { assert(controller_reserved); controller_reserved = false; }
static bool clock_ready;
bool pixlite_clock_ready(void) { return clock_ready; }
esp_err_t pixlite_set_clock(int64_t epoch)
{
    assert(epoch == 1800000000);
    clock_ready = true;
    return ESP_OK;
}
pixlite_verify_result_t pixlite_verify_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection)
{
    (void)controller; (void)password; (void)length;
    assert(authority->authorized(authority->context));
    ++inspections;
    *inspection = (pixlite_inspection_t){.version = {.minor = 9}, .intensity_read = true, .power_read = true,
        .power = {.capability = {.ports = 4, .banks = 2, .electronic_fuse = true},
            .bank_mv = {{true, 12000}, {false, 0}},
            .ports = {{{true, 0}, {false, 0}, PIXLITE_FUSE_ACTIVE},
                {{true, 8000}, {false, 0}, PIXLITE_FUSE_OVERCURRENT}}},
        .intensity = {.outputs = {[0] = {.present = true, .high_priority = true, .live_factor = 160, .programmed_factor = 96},
            [3] = {.present = true, .programmed_factor = 32}}},
        .statistics = {.address = "192.0.2.44", .has_temperature = true, .temperature = -5.5, .has_cpu = true,
            .port_count = 3, .ports = {{.has_link = true, .link_up = true, .speed = 100, .has_duplex = true},
                {.has_link = true}, {0}}}};
    return PIXLITE_VERIFY_OK;
}
pixlite_verify_result_t pixlite_arm_native_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection)
{
    assert(authority->revision == revision && authority->generation == generation &&
        authority->authorized(authority->context) && length == 7 && memcmp(password, "fixture", 7) == 0);
    ++arms;
    *inspection = (pixlite_inspection_t){.version = {.minor = 9}, .catalogue = PIXLITE_CATALOGUE_UNAVAILABLE};
    return PIXLITE_VERIFY_OK;
}
pixlite_verify_result_t pixlite_verify_colour_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection)
{
    assert(authority->authorized(authority->context));
    assert(length <= PIXLITE_PASSWORD_BYTES);
    ++inspections;
    *inspection = (pixlite_inspection_t){.colour_read = true, .colour_layout = {.channels = 5, .pixel_type = "WS2811"}};
    return PIXLITE_VERIFY_OK;
}
pixlite_verify_result_t pixlite_verify_intensity_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection)
{
    assert(authority->authorized(authority->context) && length <= PIXLITE_PASSWORD_BYTES);
    ++inspections;
    *inspection = (pixlite_inspection_t){.intensity_read = true};
    inspection->intensity.outputs[0] = (pixlite_intensity_output_t){.present = true,
        .high_priority = false, .live_factor = 0, .programmed_factor = 96};
    inspection->intensity.outputs[1] = (pixlite_intensity_output_t){.present = true,
        .high_priority = true, .live_factor = 255, .programmed_factor = 128};
    return PIXLITE_VERIFY_OK;
}
pixlite_play_result_t pixlite_play_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_play_request_t *play)
{
    assert(strcmp(controller->mac, "02ABCDEF0001") == 0 && length == 7 &&
           memcmp(password, "fixture", 7) == 0);
    if (play->action == PIXLITE_ACTION_COLOUR) {
        assert(play->colour.layout.channels == 5 && !strcmp(play->colour.layout.pixel_type, "WS2811"));
        if(play->colour.colour_16bit){const unsigned exact[]={65535,12345,1,50123,65432};for(unsigned i=0;i<5;++i)assert(play->colour.values[i]==exact[i]);assert(panel_rgb_level(play->colour.rgb_level)==32768);}
        else for (unsigned i = 0; i < 5; ++i) assert(play->colour.values[i] == i + 1);
    } else if (play->action == PIXLITE_ACTION_INTENSITY_SET || play->action == PIXLITE_ACTION_INTENSITY_RELEASE) {
        assert(play->intensity_output == 0);
        assert(play->intensity_percent == (play->action == PIXLITE_ACTION_INTENSITY_SET ? 37 : 0));
    } else assert(play->action == PIXLITE_ACTION_LIVE);
    if (!play->authorized(play->context)) return PIXLITE_PLAY_BLOCKED;
    ++output_writes;
    return PIXLITE_PLAY_VERIFIED;
}

static void check(esp_err_t (*handler)(httpd_req_t *), const char *type, const char *body,
                  void *context, change_t change, const char *status, const char *result)
{
    generation = 3;
    revision = 7;
    now = 100;
    httpd_req_t request = {.body = body, .type = type, .user_ctx = context, .status = "200 OK",
        .content_len = strlen(body), .during_body = change};
    assert(handler(&request) == ESP_OK);
    assert(strcmp(request.status, status) == 0 && strstr(request.response, result));
}

static void test_network_change(void)
{
    fixture_network_link = true;
    fixture_network_address = (esp_netif_ip_info_t){.ip = {0xc000022c}, .netmask = {0xffffff00}};
    const char *apply = "{\"operation\":\"apply\",\"revision\":7,\"settings\":{\"mode\":\"automatic\",\"ipv4\":null,\"netmask\":null,\"gateway\":null,\"dns\":null}}";
    check(write_network_change, "application/json", apply, NULL, STABLE, "409 Conflict", "unavailable");
    panel_network_web_start();
    generation = 3; revision = 7; now = 100;
    httpd_req_t foreign = {.body = apply, .type = "application/json", .status = "200 OK",
        .content_len = strlen(apply), .wrong_origin = true};
    assert(write_network_change(&foreign) == ESP_OK && !strcmp(foreign.status, "403 Forbidden"));
    check(read_network_change, "", "", NULL, STABLE, "200 OK", "{\"state\":\"none\"}");
    check(write_network_change, "text/plain", apply, NULL, STABLE, "400 Bad Request", "bounded Ethernet");
    check(write_network_change, "application/json", "{}", NULL, STABLE, "422 Unprocessable Content", "Invalid Ethernet");
    check(write_network_change, "application/json", apply, NULL, ROTATE, "409 Conflict", "credentials changed");
    check(write_network_change, "application/json", apply, NULL, EDIT, "409 Conflict", "settings or credentials");
    check(write_network_change, "application/json", apply, NULL, EXPIRE, "409 Conflict", "settings or credentials");
    const char *invalid[] = {
        "{\"operation\":\"apply\",\"revision\":7.5,\"settings\":{}}",
        "{\"operation\":\"apply\",\"revision\":7,\"settings\":{\"mode\":\"automatic\",\"ipv4\":\"192.0.2.1\",\"netmask\":null,\"gateway\":null,\"dns\":null}}",
        "{\"operation\":\"apply\",\"revision\":7,\"settings\":{\"mode\":\"static\",\"ipv4\":\"192.0.2.0\",\"netmask\":\"255.255.255.0\",\"gateway\":null,\"dns\":null}}",
        "{\"operation\":\"apply\",\"revision\":7,\"settings\":{\"mode\":\"static\",\"ipv4\":\"192.0.2.55\",\"netmask\":\"255.0.255.0\",\"gateway\":null,\"dns\":null}}",
        "{\"operation\":\"apply\",\"revision\":7,\"settings\":{\"mode\":\"static\",\"ipv4\":\"192.0.2.55\",\"netmask\":\"255.255.255.0\",\"gateway\":null,\"dns\":null,\"extra\":0}}",
    };
    for (unsigned i = 0; i < sizeof(invalid) / sizeof(*invalid); ++i)
        check(write_network_change, "application/json", invalid[i], NULL, STABLE, "422 Unprocessable Content", "Invalid Ethernet");
    generation = 3; revision = 7; now = 100;
    httpd_req_t failed = {.body = apply, .type = "application/json", .status = "200 OK",
        .content_len = strlen(apply), .send_fails = true};
    assert(write_network_change(&failed) == ESP_FAIL);
    panel_network_web_command_t command;
    assert(!panel_network_web_take(0, &command));
    check(write_network_change, "application/json", apply, NULL, STABLE, "202 Accepted", "token");
    assert(panel_network_web_take(0, &command) && command.operation == PANEL_WEB_APPLY &&
        command.generation == 3 && command.revision == 7 && command.settings.automatic);
    assert(panel_network_web_publish(command.token, PANEL_WEB_TRIAL, 0));
    check(read_network_change, "", "", NULL, STABLE, "200 OK", "\"remainingMs\":120000");
    char keep[150];
    snprintf(keep, sizeof(keep), "{\"operation\":\"keep\",\"revision\":7,\"token\":\"%s\"}", command.token);
    check(write_network_change, "application/json", keep, NULL, STABLE, "202 Accepted", "token");
    assert(panel_network_web_take(0, &command) && command.operation == PANEL_WEB_KEEP);
    assert(panel_network_web_publish(command.token, PANEL_WEB_KEPT, 0));
    puts("HTTP Ethernet handoff passed shape/IPv4/refusal checks, body-time generation/revision/deadline changes, response-send cancellation and one-shot Keep.");
}

static void test_adar_policy(void)
{
    assert(adar_control_start(true) == ESP_OK);
    const char *settings = "{\"enabled\":true,\"name\":\"Lobby panel\",\"epoch\":1}";
    check(read_adar_policy, "", "", NULL, STABLE, "200 OK", "\"enabled\":false");
    check(guarded_write_adar_policy, "application/json", settings, NULL, ROTATE, "409 Conflict", "access changed");
    check(guarded_write_adar_policy, "application/json", settings, NULL, EXPIRE, "400 Bad Request", "expired");
    check(guarded_write_adar_policy, "application/json", "{\"enabled\":1,\"name\":\"Lobby\",\"epoch\":1}",
        NULL, STABLE, "422 Unprocessable Content", "Invalid ADAR");
    check(guarded_write_adar_policy, "application/json", "{\"enabled\":true,\"name\":\"\",\"epoch\":1}",
        NULL, STABLE, "422 Unprocessable Content", "Invalid ADAR");
    check(guarded_write_adar_policy, "application/json", settings, NULL, STABLE, "200 OK", "\"epoch\":2");
    assert(fixture_adar_policy.enabled && !strcmp(fixture_adar_policy.name, "Lobby panel"));
    check(guarded_write_adar_policy, "application/json", settings, NULL, STABLE, "409 Conflict", "unconfirmed");
    check(read_adar_policy, "", "", NULL, STABLE, "200 OK", "\"epoch\":2");
    puts("HTTP ADAR settings passed admin/body deadlines, typed fields, durable shared settings and stale-write refusal.");
}

static unsigned guarded_calls;
static esp_err_t exclusive_fixture(httpd_req_t *request)
{
    (void)request;
    assert(!panel_network_reserve());
    ++guarded_calls;
    return ESP_OK;
}

static void test_colour_profile_capacity(void)
{
    panel_profile_t maximum = {.schema_version = PROFILE_SCHEMA_VERSION, .revision = 1, .brightness = 100,
        .page_count = PROFILE_MAX_PAGES, .controller_count = PROFILE_MAX_CONTROLLERS,
        .playback_count = PROFILE_MAX_PAGES * PROFILE_MAX_CUES, .wake_enabled = true};
    memset(maximum.wake_title, '"', sizeof(maximum.wake_title) - 1);
    for (unsigned i = 0; i < maximum.controller_count; ++i) {
        snprintf(maximum.controllers[i].mac, sizeof(maximum.controllers[i].mac), "02ABCDEF%04u", i);
        snprintf(maximum.controllers[i].ip, sizeof(maximum.controllers[i].ip), "192.168.255.%u", i + 1);
        memset(maximum.controllers[i].model, '"', sizeof(maximum.controllers[i].model) - 1);
        maximum.white_orders[i] = PROFILE_WHITE_COOL_WARM;
    }
    for (unsigned i = 0; i < maximum.page_count; ++i) {
        profile_page_t *page = &maximum.pages[i];
        snprintf(page->id, sizeof(page->id), "page-%059u", i);
        memset(page->name, '\\', sizeof(page->name) - 1);
        page->cue_count = PROFILE_MAX_CUES;
        for (unsigned j = 0; j < page->cue_count; ++j) {
            const unsigned slot = i * PROFILE_MAX_CUES + j;
            snprintf(page->cues[j].id, sizeof(page->cues[j].id), "cue-%016x", slot);
            memset(page->cues[j].label, '"', sizeof(page->cues[j].label) - 1);
            page->cues[j].visible = true;
            maximum.playback[slot] = (profile_cue_playback_t){.slot = slot, .mode = PROFILE_CUE_COLOUR};
            strcpy(maximum.playback[slot].mac, maximum.controllers[slot % PROFILE_MAX_CONTROLLERS].mac);
            maximum.colours[slot] = (profile_cue_colour_t){.channels = 5, .white_mode = PROFILE_COLOUR_WARM_COOL,
                .values = {65535, 65535, 65535, 65535, 65535},.bits=16,.rgb_level=32769};
            memset(maximum.colours[slot].pixel_type, '"', sizeof(maximum.colours[slot].pixel_type) - 1);
            maximum.visuals[slot] = (profile_cue_visual_t){.accent = 0xFFFFFF, .fixed = 1, .icon = 7};
        }
    }
    maximum.group_count = PROFILE_MAX_GROUPS;
    for (unsigned i = 0; i < maximum.group_count; ++i) {
        snprintf(maximum.groups[i].id, sizeof(maximum.groups[i].id), "group-%058u", i);
        memset(maximum.groups[i].name, '"', sizeof(maximum.groups[i].name) - 1);
        maximum.groups[i].members = 0xffff;
    }
    cJSON *json = profile_json(&maximum);
    assert(json);
    char *bytes = cJSON_PrintUnformatted(json);
    assert(bytes && strlen(bytes) <= PROFILE_WEB_BODY_BYTES);
    panel_profile_t decoded = {0};
    assert(parse_profile(bytes, strlen(bytes), &decoded));
    assert(decoded.controller_count == PROFILE_MAX_CONTROLLERS && decoded.playback_count == maximum.playback_count);
    assert(!memcmp(decoded.colours, maximum.colours, sizeof(maximum.colours)));
    assert(decoded.group_count == PROFILE_MAX_GROUPS && !memcmp(decoded.groups, maximum.groups, sizeof(maximum.groups)));
    printf("Maximum escaped 48-Colour-cue web profile: %u bytes within %u-byte request bound.\n", (unsigned)strlen(bytes), PROFILE_WEB_BODY_BYTES);
    cJSON_free(bytes);
    cJSON *configuration_fixture = json;
    memset(maximum.colours,0,sizeof(maximum.colours));
    for (unsigned slot = 0; slot < 48; ++slot) {
        maximum.cue_groups[slot] = slot % PROFILE_MAX_GROUPS + 1;
        maximum.playback[slot].mode = PROFILE_CUE_FILE_LOOP;
        strcpy(maximum.playback[slot].mac,maximum.controllers[0].mac);
        for (unsigned member = 0; member < PROFILE_MAX_CONTROLLERS; ++member) {
            memset(maximum.group_files[slot][member], 'v', 59);
            memcpy(maximum.group_files[slot][member]+59,".scn",5);
        }
        strcpy(maximum.playback[slot].file,maximum.group_files[slot][0]);
    }
    json = profile_json(&maximum);
    assert(json);
    bytes = cJSON_PrintUnformatted(json);
    assert(bytes && strlen(bytes) <= PROFILE_WEB_BODY_BYTES && parse_profile(bytes,strlen(bytes),&decoded));
    assert(!memcmp(decoded.group_files,maximum.group_files,sizeof(maximum.group_files)));
    printf("Maximum 48 group cues x 16 mapped files: %u bytes within %u-byte request bound.\n",(unsigned)strlen(bytes),PROFILE_WEB_BODY_BYTES);
    cJSON_free(bytes);
    cJSON *mapped = cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(
        cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(json,"pages"),0),"cues"),0),"groupPlayback");
    cJSON *mapped_files = cJSON_GetObjectItemCaseSensitive(mapped,"files");
    cJSON *mapped_first = cJSON_GetArrayItem(mapped_files,0);
    cJSON_ReplaceItemInObjectCaseSensitive(mapped_first,"file",cJSON_CreateString(""));
    bytes = cJSON_PrintUnformatted(json);
    assert(parse_profile(bytes,strlen(bytes),&decoded) && !panel_profile_group_files_complete(&decoded,0));
    cJSON_free(bytes);
    cJSON_ReplaceItemInObjectCaseSensitive(mapped_first,"file",cJSON_CreateString("Wrong.pl"));
    bytes = cJSON_PrintUnformatted(json); assert(!parse_profile(bytes,strlen(bytes),&decoded)); cJSON_free(bytes);
    cJSON_ReplaceItemInObjectCaseSensitive(mapped_first,"file",cJSON_CreateString("Lobby.scn"));
    cJSON_Delete(json);
    json = configuration_fixture;
    cJSON *groups = cJSON_GetObjectItemCaseSensitive(json, "groups");
    cJSON *first = cJSON_GetArrayItem(groups, 0);
    cJSON *members = cJSON_GetObjectItemCaseSensitive(first, "members");
    while (cJSON_GetArraySize(members) > 2) cJSON_DeleteItemFromArray(members, 2);
    bytes = cJSON_PrintUnformatted(json);
    assert(parse_profile(bytes, strlen(bytes), &decoded)); cJSON_free(bytes);
    cJSON_AddItemToArray(members, cJSON_CreateString(maximum.controllers[0].mac));
    bytes = cJSON_PrintUnformatted(json);
    assert(!parse_profile(bytes, strlen(bytes), &decoded)); cJSON_free(bytes);
    cJSON_DeleteItemFromArray(members, 2);
    cJSON_ReplaceItemInArray(members, 1, cJSON_CreateString("02FFFFFF0001"));
    bytes = cJSON_PrintUnformatted(json);
    assert(!parse_profile(bytes, strlen(bytes), &decoded)); cJSON_free(bytes);
    cJSON_ReplaceItemInArray(members, 1, cJSON_CreateString(maximum.controllers[1].mac));
    bytes = cJSON_PrintUnformatted(json);
    assert(parse_profile(bytes, strlen(bytes), &decoded)); cJSON_free(bytes);
    cJSON_AddStringToObject(first, "extra", "reject");
    bytes = cJSON_PrintUnformatted(json);
    assert(!parse_profile(bytes, strlen(bytes), &decoded)); cJSON_free(bytes);
    cJSON_Delete(json);
    puts("Group wire fixtures passed full capacity, duplicate/unknown member and unexpected-field refusal.");
}

static void test_http_origins(const char *body)
{
    const unsigned original_saves = saves, original_writes = output_writes;
    httpd_req_t request = {.type = "application/json", .body = body, .content_len = strlen(body)};
    assert(trusted_origin(&request));
    request.host_value = "192.0.2.44:80";
    assert(trusted_origin(&request));
    const char *bad_hosts[] = {"attacker.invalid", "192.0.2.44:443", "192.0.2.44:8080", "192.0.2.45", ""};
    for (unsigned i = 0; i < sizeof(bad_hosts) / sizeof(bad_hosts[0]); ++i) {
        request.host_value = bad_hosts[i];
        assert(write_profile(&request) == ESP_OK && !strcmp(request.status, "403 Forbidden"));
    }
    request.host_value = NULL;
    const char *bad_origins[] = {"https://192.0.2.44", "http://attacker.invalid", "null", "http://192.0.2.44:8080", ""};
    for (unsigned i = 0; i < sizeof(bad_origins) / sizeof(bad_origins[0]); ++i) {
        request.origin_value = bad_origins[i];
        assert(write_profile(&request) == ESP_OK && !strcmp(request.status, "403 Forbidden"));
    }
    const esp_netif_ip_info_t previous = fixture_network_address;
    fixture_network_address.ip.addr = 0xa9fe8e7f;
    request.host_value = "169.254.142.127:80"; request.origin_value = "http://169.254.142.127";
    assert(trusted_origin(&request));
    request.origin_value = "http://192.0.2.44";
    assert(!trusted_origin(&request));
    request.origin_value = "http://169.254.142.127";
    fixture_network_link = false;
    assert(!trusted_origin(&request));
    fixture_network_link = true; fixture_network_address.ip.addr = 0;
    assert(!trusted_origin(&request));
    fixture_network_address = previous;
    assert(saves == original_saves && output_writes == original_writes);
    puts("HTTP mutation admission follows the active numeric address and rejects foreign Host/Origin, wrong ports, HTTPS, link loss and stale addresses.");
}

int main(void)
{
    revision=7;generation=3;now=100;
    check(identify_panel,"","",NULL,STABLE,"503 Service Unavailable","display unavailable");
    panel_identify_ready();
    check(identify_panel,"","unexpected",NULL,STABLE,"400 Bad Request","does not accept");
    httpd_req_t identify_request={.body="",.wrong_origin=true};
    assert(identify_panel(&identify_request)==ESP_OK&&!strcmp(identify_request.status,"403 Forbidden"));
    identify_request=(httpd_req_t){.body="",.no_auth=true};
    assert(identify_panel(&identify_request)==ESP_OK&&!strcmp(identify_request.status,"401 Unauthorized"));
    identify_request=(httpd_req_t){.body="",.send_fails=true};
    assert(identify_panel(&identify_request)==ESP_FAIL);
    uint32_t identify_elapsed;
    assert(panel_identify_tick((uint64_t)now/1000,generation,&identify_elapsed)==PANEL_IDENTIFY_IDLE);
    check(identify_panel,"","",NULL,STABLE,"202 Accepted","Identification requested");
    check(identify_panel,"","",NULL,STABLE,"409 Conflict","already pending or active");
    assert(panel_identify_tick((uint64_t)now/1000,generation,&identify_elapsed)==PANEL_IDENTIFY_ACTIVE);
    now+=PANEL_IDENTIFY_MS*1000;
    assert(panel_identify_tick((uint64_t)now/1000,generation,&identify_elapsed)==PANEL_IDENTIFY_IDLE);
    assert(!output_writes);
    assert(!panel_demo_enabled());
    httpd_req_t demo_request = {.body = "true", .content_len = 4, .type = "application/json", .wrong_origin = true};
    assert(write_demo(&demo_request) == ESP_OK && !strcmp(demo_request.status, "403 Forbidden") && !panel_demo_enabled());
    demo_request.wrong_origin = false;
    demo_request.no_auth = true;
    assert(write_demo(&demo_request) == ESP_OK && !strcmp(demo_request.status, "401 Unauthorized") && !panel_demo_enabled());
    check(guarded_write_demo, "application/json", "null", NULL, STABLE, "400 Bad Request", "boolean");
    check(guarded_write_demo, "application/json", "true", NULL, ROTATE, "409 Conflict", "not confirmed");
    controller_reserved = true;
    check(guarded_write_demo, "application/json", "true", NULL, STABLE, "409 Conflict", "not confirmed");
    controller_reserved = false;
    assert(!panel_demo_enabled());
    check(guarded_write_demo, "application/json", "true", NULL, STABLE, "200 OK", "true");
    assert(panel_demo_enabled() && !controller_reserved);
    check(guarded_controller_request, "application/json", "{}", "play", STABLE, "409 Conflict", "No output commands");
    check(guarded_write_demo, "application/json", "false", NULL, STABLE, "200 OK", "false");
    assert(!panel_demo_enabled() && !controller_reserved && !output_writes);
    httpd_req_t accent_read={0};assert(read_interface_accent(&accent_read)==ESP_OK && !strcmp(accent_read.response,"#3564C8"));
    revision=7;generation=1;
    check(read_services,"","",NULL,STABLE,"200 OK","\"transport\":\"http\",\"ntpEnabled\":false");
    const char *services_body="{\"revision\":1,\"transport\":\"http\",\"ntpEnabled\":true,\"ntpServer\":\"clock.local\"}";
    httpd_req_t services_foreign={.body=services_body,.content_len=strlen(services_body),.type="application/json",.wrong_origin=true};
    assert(write_services(&services_foreign)==ESP_OK&&!strcmp(services_foreign.status,"403 Forbidden")&&fixture_services.revision==1);
    services_foreign.wrong_origin=false;services_foreign.no_auth=true;
    assert(write_services(&services_foreign)==ESP_OK&&!strcmp(services_foreign.status,"401 Unauthorized")&&fixture_services.revision==1);
    check(write_services,"application/json",services_body,NULL,ROTATE,"409 Conflict","unconfirmed");
    check(write_services,"application/json","{\"revision\":1,\"transport\":\"http\",\"ntpEnabled\":1,\"ntpServer\":\"clock.local\"}",NULL,STABLE,"422 Unprocessable Content","Invalid");
    check(write_services,"application/json","{\"revision\":1,\"transport\":\"http\",\"ntpEnabled\":true,\"ntpServer\":\"http://clock\"}",NULL,STABLE,"422 Unprocessable Content","Invalid");
    assert(fixture_services.revision==1);
    check(write_services,"application/json",services_body,NULL,STABLE,"200 OK","\"revision\":2");
    assert(fixture_services.http&&fixture_services.ntp_enabled&&!strcmp(fixture_services.ntp_server,"clock.local"));
    check(write_services,"application/json",services_body,NULL,STABLE,"409 Conflict","unconfirmed");
    check(write_services,"application/json","{\"revision\":2,\"transport\":\"https\",\"ntpEnabled\":false,\"ntpServer\":\"192.0.2.123\"}",NULL,STABLE,"200 OK","\"ntpStatus\":\"off\"");
    assert(!fixture_services.http&&!fixture_services.ntp_enabled&&!output_writes);
    panel_services_defaults(&fixture_services);
    revision=7;generation=1;
    httpd_req_t logo_request={0};assert(read_logo(&logo_request)==ESP_OK && !memcmp(logo_request.response,"PLG\1",4));
    uint8_t logo_input[sizeof(logo_fixture)];memcpy(logo_input,logo_fixture,sizeof(logo_input));logo_input[4]=0;
    logo_request=(httpd_req_t){.body=(char *)logo_input,.content_len=sizeof(logo_input),.type="application/octet-stream"};
    assert(guarded_write_logo(&logo_request)==ESP_OK && logo_saves==1 && fixture_logo[4]==1);
    logo_request=(httpd_req_t){.body=(char *)logo_input,.content_len=sizeof(logo_input),.type="application/octet-stream"};
    assert(guarded_write_logo(&logo_request)==ESP_OK && logo_saves==1 && !strcmp(logo_request.status,"409 Conflict"));
    for(unsigned fault=0;fault<5;++fault){
        logo_input[4]=1;
        logo_request=(httpd_req_t){.body=(char *)logo_input,.content_len=sizeof(logo_input),.type="application/octet-stream"};
        if(fault==0)logo_request.wrong_origin=true;
        if(fault==1)logo_request.during_body=ROTATE;
        if(fault==2)logo_request.during_body=EDIT;
        if(fault==3)logo_request.during_body=EXPIRE;
        if(fault==4)logo_input[16]=0;
        const esp_err_t logo_result=guarded_write_logo(&logo_request);
        if(logo_saves!=1 || !logo_request.status)printf("logo fault %u result %d saves %u status %s\n",fault,logo_result,logo_saves,logo_request.status?logo_request.status:"none");
        assert(logo_saves==1 && logo_request.status);
        generation=1;revision=7;now=0;
    }
    assert(!output_writes);generation=revision=0;
    const char *nul_string = "{\"id\":\"lobby\\u0000other\"}";
    assert(!bounded_json(nul_string, strlen(nul_string), 8));
    const char *layout = "{\"schemaVersion\":18,\"colourPresets\":[\"#FF0000\",\"#00FF00\",\"#0000FF\"],\"language\":\"en-US\",\"interfaceAccent\":\"#F15A2C\",\"revision\":7,\"homePage\":0,\"brightness\":64,"
        "\"idleMinutes\":5,\"wakeEnabled\":true,\"wakeTitle\":\"Touch to wake\",\"powerPageEnabled\":false,\"colourPageEnabled\":true,"
        "\"groups\":[],\"controllers\":[],\"pages\":[{\"id\":\"main\",\"name\":\"Main\",\"cues\":[]}]}";
    panel_profile_t accent_profile={0};
    cJSON *preset_doc=cJSON_Parse(layout);
    cJSON *preset_values=cJSON_GetObjectItemCaseSensitive(preset_doc,"colourPresets");
    cJSON_ReplaceItemInArray(preset_values,0,cJSON_CreateString("#123abc"));
    char *preset_bytes=cJSON_PrintUnformatted(preset_doc);
    assert(parse_profile(preset_bytes,strlen(preset_bytes),&accent_profile) && panel_profile_colour_preset(&accent_profile,0)==0x123ABC);cJSON_free(preset_bytes);
    const char *bad_presets[]={"#123456\n","#12345G","red","#1234567"};
    for(unsigned i=0;i<4;++i){cJSON_ReplaceItemInArray(preset_values,0,cJSON_CreateString(bad_presets[i]));preset_bytes=cJSON_PrintUnformatted(preset_doc);assert(!parse_profile(preset_bytes,strlen(preset_bytes),&accent_profile));cJSON_free(preset_bytes);}
    cJSON_DeleteItemFromArray(preset_values,0);preset_bytes=cJSON_PrintUnformatted(preset_doc);assert(!parse_profile(preset_bytes,strlen(preset_bytes),&accent_profile));cJSON_free(preset_bytes);cJSON_Delete(preset_doc);
    cJSON *accent_doc=cJSON_Parse(layout);
    cJSON_ReplaceItemInObjectCaseSensitive(accent_doc,"interfaceAccent",cJSON_CreateString("#3564c8"));
    char *accent_bytes=cJSON_PrintUnformatted(accent_doc);
    assert(parse_profile(accent_bytes,strlen(accent_bytes),&accent_profile) && panel_profile_accent(&accent_profile)==0x3564C8);cJSON_free(accent_bytes);
    cJSON_ReplaceItemInObjectCaseSensitive(accent_doc,"interfaceAccent",cJSON_CreateString("red"));
    accent_bytes=cJSON_PrintUnformatted(accent_doc);assert(!parse_profile(accent_bytes,strlen(accent_bytes),&accent_profile));cJSON_free(accent_bytes);cJSON_Delete(accent_doc);
    cJSON *language_doc=cJSON_Parse(layout);
    static const char *languages[]={"en-US","fr","es"};
    for(unsigned i=0;i<3;++i){
        cJSON_ReplaceItemInObjectCaseSensitive(language_doc,"language",cJSON_CreateString(languages[i]));
        char *bytes=cJSON_PrintUnformatted(language_doc);
        assert(parse_profile(bytes,strlen(bytes),&accent_profile) && accent_profile.language==i);
        cJSON_free(bytes);
    }
    cJSON_ReplaceItemInObjectCaseSensitive(language_doc,"language",cJSON_CreateString("de"));
    char *invalid_language=cJSON_PrintUnformatted(language_doc);
    assert(!parse_profile(invalid_language,strlen(invalid_language),&accent_profile));
    cJSON_free(invalid_language);cJSON_Delete(language_doc);
    cJSON *profile_body = cJSON_Parse(layout);
    cJSON *entries = cJSON_GetObjectItemCaseSensitive(profile_body, "controllers");
    cJSON *controller = cJSON_CreateObject();
    cJSON_AddItemToArray(entries, controller);
    cJSON_AddStringToObject(controller, "mac", "02ABCDEF0001");
    cJSON_AddStringToObject(controller, "ip", "192.0.2.44");
    cJSON_AddStringToObject(controller, "model", "PixLite Mk3");
    cJSON_AddStringToObject(controller, "whiteOrder", "cool-warm");
    char *profile_bytes = cJSON_PrintUnformatted(profile_body);
    panel_profile_t decoded = {0};
    assert(parse_profile(profile_bytes, strlen(profile_bytes), &decoded) && decoded.colour_page_enabled &&
        decoded.white_orders[0] == PROFILE_WHITE_COOL_WARM);
    cJSON_free(profile_bytes);
    cJSON_ReplaceItemInObjectCaseSensitive(controller, "whiteOrder", cJSON_CreateString("guess-from-model"));
    profile_bytes = cJSON_PrintUnformatted(profile_body);
    memset(&decoded, 0, sizeof(decoded));
    assert(!parse_profile(profile_bytes, strlen(profile_bytes), &decoded));
    cJSON_free(profile_bytes);
    cJSON_ReplaceItemInObjectCaseSensitive(controller, "whiteOrder", cJSON_CreateString("unassigned"));
    cJSON_ReplaceItemInObjectCaseSensitive(profile_body, "colourPageEnabled", cJSON_CreateNumber(1));
    profile_bytes = cJSON_PrintUnformatted(profile_body);
    memset(&decoded, 0, sizeof(decoded));
    assert(!parse_profile(profile_bytes, strlen(profile_bytes), &decoded));
    cJSON_free(profile_bytes);
    cJSON_Delete(profile_body);
    profile_body = cJSON_Parse(layout);
    entries = cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(profile_body, "pages"), 0), "cues");
    cJSON *cue = cJSON_CreateObject();
    cJSON_AddItemToArray(entries, cue);
    cJSON_AddStringToObject(cue, "id", "welcome");
    cJSON_AddStringToObject(cue, "label", "Venue cue");
    cJSON_AddBoolToObject(cue, "visible", true);
    cJSON_AddBoolToObject(cue, "confirmTouch", false);
    cJSON_AddNullToObject(cue, "playback");
    cJSON_AddNullToObject(cue, "groupPlayback");
    cJSON_AddStringToObject(cue, "icon", "cog");
    cJSON_AddStringToObject(cue, "accent", "#1234Ab");
    cJSON_AddStringToObject(cue, "accentMode", "fixed");
    profile_bytes = cJSON_PrintUnformatted(profile_body);
    memset(&decoded, 0, sizeof(decoded));
    assert(parse_profile(profile_bytes, strlen(profile_bytes), &decoded));
    assert(decoded.visuals[0].immediate_touch);
    assert(decoded.visuals[0].icon == 7 && decoded.visuals[0].fixed && decoded.visuals[0].accent == 0x1234AB);
    cJSON_free(profile_bytes);
    cJSON *encoded = profile_json(&decoded);
    assert(encoded);
    const cJSON *saved_cue = cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(encoded, "pages"), 0), "cues"), 0);
    assert(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(saved_cue, "confirmTouch")));
    assert(!strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(saved_cue, "accent")), "#1234AB"));
    cJSON_Delete(encoded);
    const char *fields[] = {"icon", "accent", "accentMode"};
    const char *invalid[] = {"unknown-icon", "#1234567", "automatic"};
    const char *valid_values[] = {"cog", "#1234AB", "fixed"};
    for (size_t i = 0; i < 3; ++i) {
        cJSON_ReplaceItemInObjectCaseSensitive(cue, fields[i], cJSON_CreateString(invalid[i]));
        profile_bytes = cJSON_PrintUnformatted(profile_body);
        memset(&decoded, 0, sizeof(decoded));
        assert(!parse_profile(profile_bytes, strlen(profile_bytes), &decoded));
        cJSON_free(profile_bytes);
        cJSON_ReplaceItemInObjectCaseSensitive(cue, fields[i], cJSON_CreateString(valid_values[i]));
    }
    cJSON *binding_json = cJSON_CreateObject();
    cJSON_ReplaceItemInObjectCaseSensitive(cue, "playback", binding_json);
    cJSON_AddStringToObject(binding_json, "mac", "02ABCDEF0001");
    cJSON_AddStringToObject(binding_json, "file", "");
    cJSON_AddBoolToObject(binding_json, "loop", false);
    cJSON_AddStringToObject(binding_json, "kind", "live");
    cJSON_AddNullToObject(binding_json, "colour");
    const char *kinds[] = {"live", "blank", "file"};
    const unsigned modes[] = {PROFILE_CUE_LIVE, PROFILE_CUE_BLANK, PROFILE_CUE_FILE_ONCE};
    for (unsigned i = 0; i < 3; ++i) {
        cJSON_ReplaceItemInObjectCaseSensitive(binding_json, "kind", cJSON_CreateString(kinds[i]));
        cJSON_ReplaceItemInObjectCaseSensitive(binding_json, "file", cJSON_CreateString(i == 2 ? "Venue.scn" : ""));
        profile_bytes = cJSON_PrintUnformatted(profile_body);
        memset(&decoded, 0, sizeof(decoded));
        assert(parse_profile(profile_bytes, strlen(profile_bytes), &decoded) && decoded.playback_count == 1);
        assert(decoded.playback[0].mode == modes[i]);
        cJSON_free(profile_bytes);
        encoded = profile_json(&decoded);
        const cJSON *encoded_cues = cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(encoded, "pages"), 0), "cues");
        const cJSON *encoded_binding = cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(encoded_cues, 0), "playback");
        assert(!strcmp(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(encoded_binding, "kind")), kinds[i]));
        assert(cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(encoded_binding, "loop")));
        cJSON_Delete(encoded);
    }
    const char *bad_kinds[] = {"live", "blank", "unknown", "live\n", ""};
    for (unsigned i = 0; i < 5; ++i) {
        cJSON_ReplaceItemInObjectCaseSensitive(binding_json, "kind", cJSON_CreateString(bad_kinds[i]));
        profile_bytes = cJSON_PrintUnformatted(profile_body); /* Non-file actions must have no filename. */
        memset(&decoded, 0, sizeof(decoded));
        assert(!parse_profile(profile_bytes, strlen(profile_bytes), &decoded));
        cJSON_free(profile_bytes);
    }
    cJSON_ReplaceItemInObjectCaseSensitive(binding_json, "kind", cJSON_CreateString("live"));
    cJSON_ReplaceItemInObjectCaseSensitive(binding_json, "file", cJSON_CreateString(""));
    cJSON_ReplaceItemInObjectCaseSensitive(binding_json, "loop", cJSON_CreateBool(true));
    profile_bytes = cJSON_PrintUnformatted(profile_body);
    memset(&decoded, 0, sizeof(decoded));
    assert(!parse_profile(profile_bytes, strlen(profile_bytes), &decoded));
    cJSON_free(profile_bytes);
    cJSON_ReplaceItemInObjectCaseSensitive(binding_json, "kind", cJSON_CreateString("colour"));
    cJSON_ReplaceItemInObjectCaseSensitive(binding_json, "loop", cJSON_CreateBool(false));
    cJSON *colour_json = cJSON_Parse("{\"pixelType\":\"WS2811\",\"channels\":5,\"whiteMode\":\"warm-cool\",\"values\":[0,1,2,254,255]}");
    assert(colour_json);
    cJSON_ReplaceItemInObjectCaseSensitive(binding_json, "colour", colour_json);
    profile_bytes = cJSON_PrintUnformatted(profile_body);
    memset(&decoded, 0, sizeof(decoded));
    assert(parse_profile(profile_bytes, strlen(profile_bytes), &decoded));
    assert(decoded.playback[0].mode == PROFILE_CUE_COLOUR && decoded.colours[0].channels == 5 &&
        decoded.colours[0].white_mode == PROFILE_COLOUR_WARM_COOL && decoded.colours[0].values[4] == 255);
    cJSON_free(profile_bytes);
    encoded = profile_json(&decoded);
    const cJSON *round_cues = cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(encoded, "pages"), 0), "cues");
    const cJSON *round_binding = cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(round_cues, 0), "playback");
    assert(cJSON_Compare(cJSON_GetObjectItemCaseSensitive(round_binding, "colour"), colour_json, true));
    cJSON_Delete(encoded);
    const char *bad_colour[] = {
        "null", "{\"pixelType\":\" WS2811\",\"channels\":5,\"whiteMode\":\"raw\",\"values\":[1,2,3,4,5]}",
        "{\"pixelType\":\"WS2811\",\"channels\":3,\"whiteMode\":\"warm-cool\",\"values\":[1,2,3]}",
        "{\"pixelType\":\"WS2811\",\"channels\":4,\"whiteMode\":\"raw\",\"values\":[1,2,3,256]}",
        "{\"pixelType\":\"WS2811\",\"channels\":5,\"whiteMode\":\"raw\",\"values\":[1,2,3,4.5,5]}",
        "{\"pixelType\":\"WS2811\",\"channels\":5,\"whiteMode\":\"raw\",\"values\":[1,2,3,4]}",
        "{\"pixelType\":\"WS2811\",\"channels\":5,\"whiteMode\":\"raw\",\"values\":[1,2,3,4,5],\"extra\":0}"
    };
    for (size_t i = 0; i < sizeof(bad_colour) / sizeof(bad_colour[0]); ++i) {
        cJSON_ReplaceItemInObjectCaseSensitive(binding_json, "colour", cJSON_Parse(bad_colour[i]));
        profile_bytes = cJSON_PrintUnformatted(profile_body);
        memset(&decoded, 0, sizeof(decoded));
        assert(!parse_profile(profile_bytes, strlen(profile_bytes), &decoded));
        cJSON_free(profile_bytes);
    }
    cJSON_Delete(profile_body);
    check(write_profile, "application/json", layout, NULL, ROTATE, "409 Conflict", "credentials changed");
    test_colour_profile_capacity();
    test_http_origins(layout);
    check(write_profile, "application/json", layout, NULL, EDIT, "409 Conflict", "Profile changed");
    check(write_profile, "application/json", layout, NULL, EXPIRE, "408 Request Timeout", "expired");
    check(change_passcode, "text/plain", "271828", NULL, ROTATE, "409 Conflict", "credentials changed");
    check(controller_request, "text/plain", "fixture", NULL, ROTATE, "409 Conflict", "authorization changed");
    const char *play_body = "{\"action\":\"live\",\"password\":\"fixture\"}";
    check(controller_request, "application/json", play_body, (void *)"play", ROTATE, "200 OK", "\"blocked\"");
    check(controller_request, "application/json", play_body, (void *)"play", EDIT, "200 OK", "\"blocked\"");
    check(controller_request, "application/json", play_body, (void *)"play", EXPIRE_CONTROLLER, "200 OK", "\"blocked\"");
    assert(saves == 0 && rotations == 0 && inspections == 0 && output_writes == 0);
    check(write_profile, "application/json", layout, NULL, STABLE, "200 OK", "\"revision\":8");
    check(change_passcode, "text/plain", "271828", NULL, STABLE, "204 No Content", "");
    check(controller_request, "text/plain", "fixture", NULL, STABLE, "200 OK",
        "\"statistics\":{\"address\":\"192.0.2.44\",\"temperature\":-5.5,\"cpu\":0,"
        "\"ports\":[{\"up\":true,\"speed\":100,\"fullDuplex\":false},{\"up\":false},{}]},"
        "\"intensity\":[{\"output\":0,\"highPriority\":true,\"liveFactor\":160,\"programmedFactor\":96},"
        "{\"output\":3,\"highPriority\":false,\"liveFactor\":0,\"programmedFactor\":32}],"
        "\"power\":{\"electronicFuse\":true,\"portVoltage\":false,\"banksMillivolts\":[12000,null],"
        "\"ports\":[{\"currentMilliamps\":0,\"voltageMillivolts\":null,\"fuse\":\"active\"},"
        "{\"currentMilliamps\":8000,\"voltageMillivolts\":null,\"fuse\":\"overcurrent\"},"
        "{\"currentMilliamps\":null,\"voltageMillivolts\":null,\"fuse\":\"unknown\"},"
        "{\"currentMilliamps\":null,\"voltageMillivolts\":null,\"fuse\":\"unknown\"}]}");
    check(controller_request, "application/json", play_body, (void *)"play", STABLE, "200 OK", "\"verified\"");
    assert(saves == 1 && rotations == 1 && inspections == 1 && output_writes == 1);
    httpd_req_t arm = {.body = "fixture", .type = "text/plain", .content_len = 7, .arm_native = true,
        .status = "200 OK"};
    assert(controller_request(&arm) == ESP_OK && strcmp(arm.status, "200 OK") == 0 &&
        strstr(arm.response, "\"nativeCredentialArmed\":true") && arms == 1);
    lock_policy = (profile_operator_policy_t){.generation = 1};
    const char *lock_body = "{\"enabled\":true,\"autoLockSeconds\":30,\"generation\":1,\"code\":\"9876\"}";
    check(write_operator_policy, "application/json", lock_body, NULL, ROTATE, "409 Conflict", "credentials changed");
    check(write_operator_policy, "application/json", lock_body, NULL, STABLE, "200 OK", "{\"enabled\":true,\"autoLockSeconds\":30,\"generation\":2}");
    check(write_operator_policy, "application/json", lock_body, NULL, STABLE, "409 Conflict", "settings or administrator");
    check(read_operator_policy, "application/json", "", NULL, STABLE, "200 OK", "{\"enabled\":true,\"autoLockSeconds\":30,\"generation\":2}");
    fixture_network_address = (esp_netif_ip_info_t){.ip = {0xa9fe2a0a}, .netmask = {0xffff0000}};
    fixture_network_link = false;
    check(read_network, "", "", NULL, STABLE, "200 OK", "{\"link\":\"down\",\"ipv4\":null,\"netmask\":null,\"gateway\":null,\"matchesHttpsOrigin\":null,\"activeMode\":null,\"phase\":\"idle\",\"editable\":false,\"profileRevision\":7,\"adarControl\":false,\"saved\":{\"mode\":\"static\",\"ipv4\":\"192.0.2.10\",\"netmask\":\"255.255.255.0\",\"gateway\":\"192.0.2.1\",\"dns\":null},\"clockReady\":false}");
    check(read_last_action, "", "", NULL, STABLE, "200 OK", "null");
    last_action_available = true;
    check(read_last_action, "", "", NULL, STABLE, "200 OK",
        "{\"outcome\":\"Playback outcome unknown. Check controller.\",\"action\":\"Play on loop\","
        "\"model\":\"PixLite A4-S Mk3\",\"address\":\"192.0.2.44\",\"file\":\"Evening.pl\"}");
    change_during_snapshot = true;
    check(read_last_action, "", "", NULL, STABLE, "409 Conflict", "Panel settings or credentials changed");
    change_during_snapshot = false;
    group_action_available=true;
    check(read_last_action,"","",NULL,STABLE,"200 OK","\"mac\":\"02ABCDEF0016\"");
    check(read_last_action,"","",NULL,STABLE,"200 OK","\"action\":\"Play once\",\"file\":\"Lobby.scn\",\"outcome\":\"Media missing\"");
    check(read_last_action,"","",NULL,STABLE,"200 OK","\"outcome\":\"Scene missing from playlist\"");
    group_action_available=false;
    check(read_observations, "", "", NULL, STABLE, "503 Service Unavailable", "Panel observations unavailable");
    observations_available = true;
    check(read_observations, "", "", NULL, STABLE, "200 OK",
        "{\"controllers\":[{\"mac\":\"02ABCDEF0001\",\"phase\":\"online\",\"blocked\":false},"
        "{\"mac\":\"02ABCDEF0002\",\"phase\":\"offline\",\"blocked\":true}],\"missingCueSlots\":[47],\"revision\":7,\"demo\":false,\"playing\":[42]}");
    change_during_snapshot = true;
    check(read_observations, "", "", NULL, STABLE, "409 Conflict", "Panel settings or credentials changed");
    change_during_snapshot = false;
    check(read_observations, "", "body", NULL, STABLE, "403 Forbidden", "Use the panel workspace");
    httpd_req_t cross_origin_clock = {.type = "text/plain", .body = "1800000000", .content_len = 10, .wrong_origin = true};
    fixture_network_link = true;
    assert(write_clock(&cross_origin_clock) == ESP_OK && strcmp(cross_origin_clock.status, "403 Forbidden") == 0 &&
        cross_origin_clock.offset == 0);
    check(write_clock, "text/plain", "1800000000", NULL, ROTATE, "409 Conflict", "Clock update refused");
    check(write_clock, "text/plain", "1800000000", NULL, EXPIRE, "409 Conflict", "Clock update refused");
    check(write_clock, "text/plain", "180000000x", NULL, STABLE, "400 Bad Request", "Expected UTC epoch seconds");
    assert(!clock_ready);
    check(write_clock, "text/plain", "1800000000", NULL, STABLE, "204 No Content", "");
    check(write_clock, "text/plain", "1800000000", NULL, STABLE, "204 No Content", "");
    fixture_network_link = true;
    check(read_network, "", "", NULL, STABLE, "200 OK", "{\"link\":\"up\",\"ipv4\":\"169.254.42.10\",\"netmask\":\"255.255.0.0\",\"gateway\":null,\"matchesHttpsOrigin\":false,\"activeMode\":\"automatic\",\"phase\":\"idle\",\"editable\":false,\"profileRevision\":7,\"adarControl\":false,\"saved\":{\"mode\":\"static\",\"ipv4\":\"192.0.2.10\",\"netmask\":\"255.255.255.0\",\"gateway\":\"192.0.2.1\",\"dns\":null},\"clockReady\":true}");
    fixture_numeric_origin = true;
    panel_ethernet_publish(PANEL_ETHERNET_TRIAL);
    check(read_network, "", "", NULL, STABLE, "200 OK", "{\"link\":\"up\",\"ipv4\":\"169.254.42.10\",\"netmask\":\"255.255.0.0\",\"gateway\":null,\"matchesHttpsOrigin\":false,\"activeMode\":\"automatic\",\"phase\":\"trial\",\"editable\":false,\"profileRevision\":7,\"adarControl\":false,\"saved\":{\"mode\":\"static\",\"ipv4\":\"192.0.2.10\",\"netmask\":\"255.255.255.0\",\"gateway\":\"192.0.2.1\",\"dns\":null},\"clockReady\":true}");
    fixture_network_changes = true;
    check(read_network, "", "", NULL, STABLE, "409 Conflict", "Ethernet settings or credentials changed. Read again.");
    fixture_network_changes = fixture_numeric_origin = false;
    panel_ethernet_publish(PANEL_ETHERNET_IDLE);
    fixture_network_address.ip.addr = 0;
    check(read_network, "", "", NULL, STABLE, "200 OK", "{\"link\":\"up\",\"ipv4\":null,\"netmask\":null,\"gateway\":null,\"matchesHttpsOrigin\":null,\"activeMode\":null,\"phase\":\"idle\",\"editable\":false,\"profileRevision\":7,\"adarControl\":false,\"saved\":{\"mode\":\"static\",\"ipv4\":\"192.0.2.10\",\"netmask\":\"255.255.255.0\",\"gateway\":\"192.0.2.1\",\"dns\":null},\"clockReady\":true}");
    fixture_network_address = (esp_netif_ip_info_t){.ip = {0xc000022c}, .netmask = {0xffffff00}};
    check(read_firmware_status, "application/json", "", NULL, STABLE, "200 OK",
        "{\"release\":2,\"state\":\"ready\",\"recoveryReady\":true,\"runningSlot\":\"ota_0\",\"bootSlot\":\"ota_0\"}");
    static char firmware[8192];
    const httpd_req_t upload = {.body = firmware, .type = "application/octet-stream", .content_len = sizeof(firmware)};
    httpd_req_t rejected = upload;
    rejected.wrong_origin = true;
    assert(stage_firmware(&rejected) == ESP_FAIL && !rejected.offset && !ota_stages);
    rejected = upload;
    rejected.encoded = true;
    assert(stage_firmware(&rejected) == ESP_FAIL && !rejected.offset && !ota_stages);
    rejected = upload;
    rejected.during_body = ROTATE;
    assert(stage_firmware(&rejected) == ESP_FAIL && rejected.offset == 13 && !firmware_pending.image.size);
    httpd_req_t accepted = upload;
    assert(stage_firmware(&accepted) == ESP_OK && strcmp(accepted.status, "201 Created") == 0);
    assert(accepted.offset == sizeof(firmware) && strlen(accepted.response) == 32 && !ota_activations);
    assert(strcmp(accepted.staged_release, "3") == 0);
    httpd_req_t activate = {.stage_token = "invalid"};
    assert(activate_firmware(&activate) == ESP_OK && strcmp(activate.status, "409 Conflict") == 0 && !ota_activations);
    activate.stage_token = accepted.response;
    ++revision;
    assert(activate_firmware(&activate) == ESP_OK && strcmp(activate.status, "409 Conflict") == 0 && !ota_activations);
    accepted = upload;
    assert(stage_firmware(&accepted) == ESP_OK && strcmp(accepted.status, "201 Created") == 0);
    activate.stage_token = accepted.response;
    assert(discard_firmware(&activate) == ESP_OK && strcmp(activate.status, "200 OK") == 0);
    assert(!firmware_pending.image.size && ota_activations == 0);
    assert(activate_firmware(&activate) == ESP_OK && strcmp(activate.status, "409 Conflict") == 0);
    accepted = upload;
    assert(stage_firmware(&accepted) == ESP_OK && strcmp(accepted.status, "201 Created") == 0);
    activate.stage_token = accepted.response;
    assert(activate_firmware(&activate) == ESP_OK && strcmp(activate.status, "200 OK") == 0 && ota_activations == 1);
    assert(activate_firmware(&activate) == ESP_OK && strcmp(activate.status, "409 Conflict") == 0 && ota_activations == 1);
    check(read_firmware_status, "application/json", "", NULL, STABLE, "200 OK",
        "{\"release\":2,\"state\":\"restart-required\",\"runningSlot\":\"ota_0\",\"bootSlot\":\"ota_1\"}");
    assert(panel_network_reserve());
    const unsigned before_stages = ota_stages;
    rejected = upload;
    assert(guarded_stage_firmware(&rejected) == ESP_FAIL && rejected.offset == 0 &&
           strcmp(rejected.status, "409 Conflict") == 0 && ota_stages == before_stages);
    assert(!panel_network_reserve());
    panel_network_release();
    assert(panel_network_reserve());
    background_active = background_releases = true;
    httpd_req_t waiting = {0};
    assert(guarded_request(&waiting, exclusive_fixture) == ESP_OK && guarded_calls == 1);
    assert(background_pauses && background_waits == 1 && !background_active);
    assert(panel_network_reserve());
    background_active = true;
    assert(guarded_request(&waiting, exclusive_fixture) == ESP_FAIL && guarded_calls == 1);
    assert(strcmp(waiting.status, "409 Conflict") == 0 && !waiting.offset && background_waits == 201);
    assert(!panel_network_reserve());
    panel_network_release();
    background_active = false;
    const unsigned before_colour = output_writes;
    const char *colour_body = "{\"action\":\"colour\",\"pixelType\":\"WS2811\",\"channels\":[1,2,3,4,5],\"password\":\"fixture\"}";
    check(controller_request, "application/json", colour_body, (void *)"play", ROTATE, "200 OK", "\"blocked\"");
    check(controller_request, "application/json", colour_body, (void *)"play", EDIT, "200 OK", "\"blocked\"");
    check(controller_request, "application/json", "{\"action\":\"colour\",\"pixelType\":\"WS2811\",\"channels\":[1,2,3,4,256],\"password\":\"fixture\"}",
        (void *)"play", STABLE, "400 Bad Request", "Invalid playback");
    assert(output_writes == before_colour);
    check(controller_request, "application/json", colour_body, (void *)"play", STABLE, "200 OK", "\"verified\"");
    assert(output_writes == before_colour + 1);
    generation = 3; revision = 7; now = 100;
    char maximum_password[PIXLITE_PASSWORD_BYTES + 1];
    memset(maximum_password, 'x', PIXLITE_PASSWORD_BYTES);
    maximum_password[PIXLITE_PASSWORD_BYTES] = 0;
    httpd_req_t colour_read = {.body = maximum_password, .content_len = PIXLITE_PASSWORD_BYTES,
        .type = "text/plain", .colour_layout = true, .status = "200 OK"};
    assert(controller_request(&colour_read) == ESP_OK && !strcmp(colour_read.status, "200 OK"));
    assert(strstr(colour_read.response, "\"pixelType\":\"WS2811\",\"channels\":5,\"playbackEnabled\":true"));
    assert(output_writes == before_colour + 1 && !colour_read.body[PIXLITE_PASSWORD_BYTES]);
    colour_read.offset = 0; colour_read.arm_native = true;
    assert(controller_request(&colour_read) == ESP_OK && !strcmp(colour_read.status, "400 Bad Request"));
    assert(output_writes == before_colour + 1);
    httpd_req_t intensity_read = {.body = "fixture", .content_len = 7, .type = "text/plain",
        .intensity_read = true, .status = "200 OK"};
    const unsigned before_intensity = output_writes, before_arms = arms;
    assert(controller_request(&intensity_read) == ESP_OK && !strcmp(intensity_read.status, "200 OK"));
    assert(strstr(intensity_read.response, "\"output\":0,\"highPriority\":false,\"liveFactor\":0,\"programmedFactor\":96"));
    assert(strstr(intensity_read.response, "\"output\":1,\"highPriority\":true,\"liveFactor\":255,\"programmedFactor\":128"));
    assert(strstr(intensity_read.response, "\"playbackEnabled\":true") && arms == before_arms);
    intensity_read.offset = 0; intensity_read.colour_layout = true;
    assert(controller_request(&intensity_read) == ESP_OK && !strcmp(intensity_read.status, "400 Bad Request"));
    intensity_read.offset = 0; intensity_read.colour_layout = false; intensity_read.arm_native = true;
    assert(controller_request(&intensity_read) == ESP_OK && !strcmp(intensity_read.status, "400 Bad Request"));
    const char *set_intensity = "{\"action\":\"intensity-set\",\"output\":0,\"percent\":37,\"password\":\"fixture\"}";
    const char *release_intensity = "{\"action\":\"intensity-release\",\"output\":0,\"password\":\"fixture\"}";
    check(controller_request, "application/json", set_intensity, (void *)"play", ROTATE, "200 OK", "\"blocked\"");
    check(controller_request, "application/json", set_intensity, (void *)"play", EDIT, "200 OK", "\"blocked\"");
    const char *invalid_intensity[] = {
        "{\"action\":\"intensity-set\",\"output\":9,\"percent\":37,\"password\":\"fixture\"}",
        "{\"action\":\"intensity-set\",\"output\":0.5,\"percent\":37,\"password\":\"fixture\"}",
        "{\"action\":\"intensity-set\",\"output\":0,\"percent\":101,\"password\":\"fixture\"}",
        "{\"action\":\"intensity-set\",\"output\":0,\"percent\":-1,\"password\":\"fixture\"}",
        "{\"action\":\"intensity-set\",\"output\":0,\"percent\":37.5,\"password\":\"fixture\"}",
        "{\"action\":\"intensity-release\",\"output\":0,\"percent\":37,\"password\":\"fixture\"}",
        "{\"action\":\"intensity-release\",\"output\":\"0\",\"password\":\"fixture\"}",
        "{\"action\":\"intensity-set\",\"output\":0,\"password\":\"fixture\"}"
    };
    for (unsigned i = 0; i < sizeof(invalid_intensity) / sizeof(*invalid_intensity); ++i)
        check(controller_request, "application/json", invalid_intensity[i], (void *)"play", STABLE, "400 Bad Request", "Invalid playback");
    assert(output_writes == before_intensity);
    check(controller_request, "application/json", set_intensity, (void *)"play", STABLE, "200 OK", "\"verified\"");
    check(controller_request, "application/json", release_intensity, (void *)"play", STABLE, "200 OK", "\"verified\"");
    assert(output_writes == before_intensity + 2);
    test_network_change();
    test_adar_policy();
    const char *precision_request="{\"action\":\"colour\",\"pixelType\":\"WS2811\",\"channels\":[65535,12345,1,50123,65432],\"colorRes\":\"16Bit\",\"rgbLevel\":32768,\"password\":\"fixture\"}";
    check(controller_request,"application/json",precision_request,(void *)"play",STABLE,"200 OK","\"verified\"");
    cJSON *precision_saved=cJSON_Parse("{\"pixelType\":\"WS2811\",\"channels\":5,\"whiteMode\":\"raw\",\"values\":[65535,12345,1,50123,65432],\"colorRes\":\"16Bit\",\"rgbLevel\":0}");
    profile_cue_colour_t precision_colour;assert(parse_saved_colour(precision_saved,&precision_colour));
    assert(precision_colour.bits==16 && panel_rgb_level(precision_colour.rgb_level)==0 && precision_colour.values[4]==65432);
    cJSON_ReplaceItemInObjectCaseSensitive(precision_saved,"rgbLevel",cJSON_CreateNumber(65536));assert(!parse_saved_colour(precision_saved,&precision_colour));
    cJSON_ReplaceItemInObjectCaseSensitive(precision_saved,"rgbLevel",cJSON_CreateNumber(65535));
    cJSON_ReplaceItemInObjectCaseSensitive(precision_saved,"colorRes",cJSON_CreateString("8Bit"));assert(!parse_saved_colour(precision_saved,&precision_colour));
    cJSON_DeleteItemFromObjectCaseSensitive(precision_saved,"colorRes");assert(!parse_saved_colour(precision_saved,&precision_colour));cJSON_Delete(precision_saved);
    puts("HTTP profile, controller and bench OTA admission fixtures passed.");
}
