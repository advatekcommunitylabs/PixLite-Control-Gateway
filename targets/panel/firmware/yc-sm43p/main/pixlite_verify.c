#include "pixlite_verify.h"
#include "pixlite_cues.h"
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#endif

#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/time.h>
#include <time.h>

#include "board_ethernet_ch390.h"
#include "esp_http_client.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_transport_tcp.h"
#include "esp_transport_ws.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "mbedtls/base64.h"
#include "mbedtls/platform_util.h"
#include "mbedtls/sha256.h"
#include "panel_network.h"
#include "panel_services.h"

#ifdef ADVATEK_PIXLITE_TRUST
extern const char pixlite_ca[] asm("_binary_pixlite_ca_pem_start");
static const char *const trusted_ca = pixlite_ca;
#else
static const char *const trusted_ca = NULL;
#endif

enum { RESPONSE_BYTES = 2048, RESPONSE_FAILED = -1, RESPONSE_LIMIT = -2 };
/* Keep the bounded TLS and catalogue work exclusive across the web and panel. */
static atomic_flag controller_busy = ATOMIC_FLAG_INIT;
static atomic_bool clock_provisioned;
static atomic_bool background_running, background_revoked;
static atomic_uint foreground_waiters;
static atomic_uint native_credential_epoch;

unsigned pixlite_native_credential_epoch(void)
{
    return atomic_load(&native_credential_epoch);
}

void pixlite_pause_background(void)
{
    atomic_store(&background_revoked, true);
}

bool pixlite_background_active(void)
{
    return atomic_load(&background_running);
}

static bool lock_controller(bool background, bool (*authorized)(void *), void *context)
{
    if (background) {
        if (atomic_exchange(&background_running, true)) return false;
        atomic_store(&background_revoked, false);
        if (atomic_load(&foreground_waiters) || !panel_network_reserve()) {
            atomic_store(&background_running, false);
            return false;
        }
        if (atomic_flag_test_and_set(&controller_busy)) {
            panel_network_release();
            atomic_store(&background_running, false);
            return false;
        }
        return true;
    }
    atomic_fetch_add(&foreground_waiters, 1);
    atomic_store(&background_revoked, true);
    bool acquired = !atomic_flag_test_and_set(&controller_busy);
    const bool can_wait = atomic_load(&background_running);
    for (unsigned attempt = 0; !acquired && can_wait && attempt < 200; ++attempt) {
        if (authorized && !authorized(context)) break;
        vTaskDelay(pdMS_TO_TICKS(10));
        acquired = !atomic_flag_test_and_set(&controller_busy);
    }
    atomic_fetch_sub(&foreground_waiters, 1);
    if (acquired && authorized && !authorized(context)) {
        atomic_flag_clear(&controller_busy);
        acquired = false;
    }
    return acquired;
}

bool pixlite_clock_ready(void)
{
    return atomic_load(&clock_provisioned);
}
bool pixlite_https_supported(void) { return trusted_ca != NULL; }
bool pixlite_api_ready(void)
{
    return panel_services_available() && (panel_services_http() || (trusted_ca && pixlite_clock_ready()));
}
bool pixlite_settings_reserve(void) { return !atomic_flag_test_and_set(&controller_busy); }
void pixlite_settings_release(void) { atomic_flag_clear(&controller_busy); }

static esp_err_t set_clock(int64_t epoch, uint32_t ntp_revision)
{
    /* Bench clock input accepts UTC dates from 2026 through 2099. */
    if (epoch < INT64_C(1767225600) || epoch >= INT64_C(4102444800)) return ESP_ERR_INVALID_ARG;
    if (atomic_flag_test_and_set(&controller_busy)) return ESP_ERR_INVALID_STATE;
    if (ntp_revision) {
        panel_services_t settings;
        if (!panel_services_read(&settings) || !settings.ntp_enabled || settings.revision != ntp_revision) {
            atomic_flag_clear(&controller_busy); return ESP_ERR_INVALID_STATE;
        }
    }
    const time_t now = time(NULL);
    const struct timeval requested = {.tv_sec = (time_t)epoch, .tv_usec = 0};
    esp_err_t result = ESP_ERR_INVALID_STATE;
    result = epoch == now || settimeofday(&requested, NULL) == 0 ? ESP_OK : ESP_FAIL;
    if (result == ESP_OK) atomic_store(&clock_provisioned, true);
    atomic_flag_clear(&controller_busy);
    return result;
}
esp_err_t pixlite_set_clock(int64_t epoch) { return set_clock(epoch, 0); }
esp_err_t pixlite_set_ntp_clock(int64_t epoch, uint32_t revision)
{
    return revision ? set_clock(epoch, revision) : ESP_ERR_INVALID_ARG;
}

enum { OPERATOR_TOKEN_BYTES = 44, NATIVE_CREDENTIAL_US = 900000000 };
typedef struct {
    char mac[sizeof(((profile_controller_t *)0)->mac)];
    char ip[sizeof(((profile_controller_t *)0)->ip)];
    char token[OPERATOR_TOKEN_BYTES];
    uint32_t revision;
    unsigned generation;
    int64_t expires;
} native_credential_t;
static native_credential_t native_credentials[PROFILE_MAX_CONTROLLERS];

/* All credential access is under the same gate as controller I/O. */
static void prune_native_credentials(uint32_t revision, unsigned generation)
{
    const int64_t now = esp_timer_get_time();
    for (size_t i = 0; i < PROFILE_MAX_CONTROLLERS; ++i) {
        native_credential_t *entry = &native_credentials[i];
        if (entry->expires && (entry->expires <= now || entry->revision != revision || entry->generation != generation)) {
            mbedtls_platform_zeroize(entry, sizeof(*entry));
        }
    }
}

void pixlite_prune_native_credentials(uint32_t revision, unsigned generation)
{
    if (atomic_flag_test_and_set(&controller_busy)) return;
    prune_native_credentials(revision, generation);
    atomic_flag_clear(&controller_busy);
}

static native_credential_t *find_native_credential(const profile_controller_t *controller, bool add)
{
    native_credential_t *available = NULL;
    for (size_t i = 0; i < PROFILE_MAX_CONTROLLERS; ++i) {
        native_credential_t *entry = &native_credentials[i];
        if (!entry->expires) {
            if (!available) available = entry;
        } else if (!strcmp(entry->mac, controller->mac) && !strcmp(entry->ip, controller->ip)) {
            return entry;
        }
    }
    return add ? available : NULL;
}

typedef struct {
    unsigned opened;
    bool verified_tls;
    bool peer_closes;
} pixlite_http_session_t;

static esp_err_t track_connection(esp_http_client_event_t *event)
{
    pixlite_http_session_t *session = event->user_data;
    if (event->event_id == HTTP_EVENT_ON_CONNECTED) {
        ++session->opened;
        session->peer_closes = false;
    } else if (event->event_id == HTTP_EVENT_ON_HEADER && event->header_key && event->header_value &&
        !strcasecmp(event->header_key, "Connection") && !strcasecmp(event->header_value, "close")) {
        session->peer_closes = true;
    }
    return ESP_OK;
}

static esp_http_client_handle_t open_client(const profile_controller_t *controller, struct ifreq *wired, const char *path,
                                            const char *query, pixlite_http_session_t *session)
{
    const bool use_tls = !panel_services_http();
    *session = (pixlite_http_session_t){.verified_tls = use_tls};
    const esp_http_client_config_t config = {
        .host = controller->ip, .port = use_tls ? 4443 : 80, .path = path, .query = query,
        .transport_type = use_tls ? HTTP_TRANSPORT_OVER_SSL : HTTP_TRANSPORT_OVER_TCP,
        .cert_pem = use_tls ? trusted_ca : NULL,
        /* Factory certificate identity follows the saved MAC, independently of its current IP. */
        .common_name = use_tls ? controller->mac : NULL,
        .method = query ? HTTP_METHOD_POST : HTTP_METHOD_GET, .if_name = wired,
        .timeout_ms = 1500, .disable_auto_redirect = true, .max_authorization_retries = -1,
        .buffer_size = 512, .event_handler = track_connection, .user_data = session,
    };
    return esp_http_client_init(&config);
}

static bool current_connection(const pixlite_http_session_t *session, unsigned request_connection)
{
    return request_connection && session->opened == request_connection &&
        (session->verified_tls || request_connection == 1);
}

static unsigned begin_https(esp_http_client_handle_t client, const pixlite_http_session_t *session, int bytes)
{
    // The streaming HTTP client leaves a completed close response connected.
    // Reopen before writing, only when TLS can reauthenticate the saved MAC.
    if (session->peer_closes && (!session->verified_tls || esp_http_client_close(client) != ESP_OK)) return 0;
    if ((bytes && esp_http_client_set_header(client, "Content-Type", "application/json") != ESP_OK) ||
        esp_http_client_open(client, bytes) != ESP_OK) return 0;
    // A replacement HTTPS connection authenticates the same device certificate.
    // Plain HTTP must stay on the socket that was checked with constantRead.
    return current_connection(session, session->opened) ? session->opened : 0;
}

typedef struct {
    bool (*authorized)(void *);
    void *context;
} io_authority_t;

static bool io_allowed(const io_authority_t *authority)
{
    return !authority || !authority->authorized || authority->authorized(authority->context);
}

/* The caller provides one extra byte to distinguish a full response from a truncated one. */
static int read_response(esp_http_client_handle_t client, const pixlite_http_session_t *session,
    unsigned request_connection, char *response, int maximum, const io_authority_t *authority)
{
    if (!io_allowed(authority)) return RESPONSE_FAILED;
    const int64_t content_length = esp_http_client_fetch_headers(client);
    if (!io_allowed(authority) || content_length < 0 || esp_http_client_get_status_code(client) != 200) return RESPONSE_FAILED;
    if (content_length > maximum) return RESPONSE_LIMIT;

    int used = 0;
    do {
        if (!io_allowed(authority)) return RESPONSE_FAILED;
        const int count = esp_http_client_read(client, response + used, maximum + 1 - used);
        if (!io_allowed(authority)) return RESPONSE_FAILED;
        if (count <= 0) break;
        used += count;
    } while (used <= maximum && !esp_http_client_is_complete_data_received(client));
    if (used > maximum) return RESPONSE_LIMIT;
    if (used > 0 && current_connection(session, request_connection) && esp_http_client_is_complete_data_received(client) &&
        (esp_http_client_is_chunked_response(client) || content_length == used)) return used;
    return RESPONSE_FAILED;
}

static int read_https(esp_http_client_handle_t client, const pixlite_http_session_t *session,
                      const char *body, char *response, int maximum, const io_authority_t *authority)
{
    const int bytes = body ? (int)strlen(body) : 0;
    if (!io_allowed(authority)) return RESPONSE_FAILED;
    const unsigned request_connection = begin_https(client, session, bytes);
    if (!request_connection || !io_allowed(authority) ||
        (body && esp_http_client_write(client, body, bytes) != bytes)) return RESPONSE_FAILED;
    return read_response(client, session, request_connection, response, maximum, authority);
}

static bool operator_token(const unsigned char *password, size_t length, char token[OPERATOR_TOKEN_BYTES])
{
    if (!length) return true;
    if (!password || length > PIXLITE_PASSWORD_BYTES) return false;
    unsigned char hash[32] = {0}, encoded[45] = {0};
    size_t written = 0;
    bool valid = mbedtls_sha256(password, length, hash, 0) == 0 &&
        mbedtls_base64_encode(encoded, sizeof(encoded), &written, hash, sizeof(hash)) == 0 &&
        written == 44 && encoded[43] == '=';
    if (valid) {
        for (size_t i = 0; i < 43; ++i) {
            if (encoded[i] == '+') encoded[i] = '-';
            if (encoded[i] == '/') encoded[i] = '_';
        }
        memcpy(token, encoded, OPERATOR_TOKEN_BYTES - 1);
        token[OPERATOR_TOKEN_BYTES - 1] = 0;
    }
    mbedtls_platform_zeroize(hash, sizeof(hash));
    mbedtls_platform_zeroize(encoded, sizeof(encoded));
    return valid;
}

/* Classify absence only after a complete list. Hidden media remains blocked. */
static pixlite_play_result_t check_catalogue_file(const pixlite_inspection_t *inspection, const char *file)
{
    if (inspection->catalogue != PIXLITE_CATALOGUE_COMPLETE || !pixlite_valid_media_name(file)) return PIXLITE_PLAY_BLOCKED;
    const cJSON *entry;
    cJSON_ArrayForEach(entry, inspection->files) {
        const char *name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "name"));
        if (name && strcmp(name, file) == 0) {
            return cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(entry, "visible")) ? PIXLITE_PLAY_VERIFIED : PIXLITE_PLAY_BLOCKED;
        }
    }
    return PIXLITE_PLAY_MEDIA_NOT_IN_CATALOGUE;
}

static bool is_intensity_action(pixlite_action_t action)
{
    return action == PIXLITE_ACTION_INTENSITY_SET || action == PIXLITE_ACTION_INTENSITY_RELEASE;
}

static bool action_matches(const pixlite_status_t *status, const pixlite_play_request_t *play)
{
    switch (play->action) {
    case PIXLITE_ACTION_FILE:
        return pixlite_status_matches_file(status, play->file, play->loop);
    case PIXLITE_ACTION_BLANK:
        return strcmp(status->mode, "playback") == 0 && status->operation &&
            strcmp(status->operation, "Blank") == 0 && status->has_continuous && status->continuous &&
            !status->has_error && !status->paused;
    case PIXLITE_ACTION_LIVE:
        return strcmp(status->mode, "live") == 0;
    default:
        return false;
    }
}

static int read_ws_reply(esp_transport_handle_t ws, const char *request,
    char *body, int capacity, const io_authority_t *authority);

static pixlite_play_result_t apply_action(esp_http_client_handle_t client, const pixlite_http_session_t *session,
    esp_transport_handle_t ws, const pixlite_inspection_t *inspection, const pixlite_play_request_t *play, char *response)
{
    const io_authority_t authority = {.authorized = play->authorized, .context = play->context};
    const bool intensity = is_intensity_action(play->action);
    const bool release = play->action == PIXLITE_ACTION_INTENSITY_RELEASE;
    if (play->action == PIXLITE_ACTION_COLOUR && (!inspection->colour_read ||
        !pixlite_colour_layout_matches(&play->colour.layout, &inspection->colour_layout))) return PIXLITE_PLAY_BLOCKED;
    if (intensity) {
        if (!inspection->intensity_read || play->intensity_output >= PIXLITE_INTENSITY_OUTPUTS ||
            !inspection->intensity.outputs[play->intensity_output].present) return PIXLITE_PLAY_BLOCKED;
    } else if (!inspection->status.mode ||
        (strcmp(inspection->status.mode, "live") != 0 && strcmp(inspection->status.mode, "playback") != 0) ||
        (inspection->status.operation && strcmp(inspection->status.operation, "File") == 0 && !inspection->status.file[0]) ||
        (play->action == PIXLITE_ACTION_FILE && inspection->status.has_error)) return PIXLITE_PLAY_BLOCKED;
    char file_command[256];
    const char *command = file_command;
    const char *response_type = "modePlayback";
    int length;
    switch (play->action) {
    case PIXLITE_ACTION_FILE: {
        const pixlite_play_result_t check = check_catalogue_file(inspection, play->file);
        if (check != PIXLITE_PLAY_VERIFIED) return check;
        length = (int)pixlite_file_request(4, play->file, play->loop, file_command, sizeof(file_command));
        break;
    }
    case PIXLITE_ACTION_BLANK:
        command = "{\"req\":\"modePlayback\",\"id\":4,\"params\":{\"op\":\"Blank\",\"durMs\":0}}";
        length = (int)strlen(command);
        break;
    case PIXLITE_ACTION_LIVE:
        command = "{\"req\":\"modeLive\",\"id\":4}";
        response_type = "modeLive";
        length = (int)strlen(command);
        break;
    case PIXLITE_ACTION_INTENSITY_SET:
    case PIXLITE_ACTION_INTENSITY_RELEASE:
        length = (int)pixlite_intensity_request(4, play->intensity_output, release, play->intensity_percent,
            file_command, sizeof(file_command));
        break;
    case PIXLITE_ACTION_COLOUR:
        length = (int)pixlite_colour_request(4, &play->colour, file_command, sizeof(file_command));
        break;
    default:
        return PIXLITE_PLAY_BLOCKED;
    }
    if (length == 0 || !board_ethernet_ch390_link_up() || !play->authorized(play->context)) return PIXLITE_PLAY_BLOCKED;
    const unsigned request_connection = ws ? 0 : begin_https(client, session, length);
    if ((!ws && !request_connection) || !board_ethernet_ch390_link_up() ||
        !play->authorized(play->context)) return PIXLITE_PLAY_BLOCKED;

    /* Once a body write is attempted, an incomplete response is an unknown outcome. */
    int bytes;
    if (ws) {
        bytes = read_ws_reply(ws, command, response, PIXLITE_STATUS_BYTES, &authority);
    } else {
        if (esp_http_client_write(client, command, length) != length) return PIXLITE_PLAY_UNKNOWN;
        bytes = read_response(client, session, request_connection, response, PIXLITE_STATUS_BYTES, &authority);
    }
    if (bytes < 0) return PIXLITE_PLAY_UNKNOWN;
    uint16_t error_code = 0;
    const pixlite_ack_t ack = intensity ? pixlite_intensity_ack(response, (size_t)bytes, 4) :
        pixlite_mode_ack(response, (size_t)bytes, 4, response_type, &error_code);
    if (ack == PIXLITE_ACK_REJECTED && play->action == PIXLITE_ACTION_FILE && error_code == PIXLITE_FILE_NOT_FOUND)
        return PIXLITE_PLAY_MEDIA_MISSING;
    if (ack == PIXLITE_ACK_REJECTED) return PIXLITE_PLAY_REJECTED;
    if (ack != PIXLITE_ACK_ACCEPTED) return PIXLITE_PLAY_UNKNOWN;

    const char *readback = intensity ? "{\"req\":\"statusRead\",\"id\":5,\"params\":{\"path\":[\"outInt\"]}}" :
        "{\"req\":\"statusRead\",\"id\":5}";
    if (intensity && (!board_ethernet_ch390_link_up() || !play->authorized(play->context))) return PIXLITE_PLAY_ACCEPTED;
    bytes = ws ? read_ws_reply(ws, readback, response, PIXLITE_STATUS_BYTES, &authority) :
        read_https(client, session, readback, response, PIXLITE_STATUS_BYTES, &authority);
    if (intensity) {
        pixlite_intensity_t observed;
        return bytes > 0 && play->authorized(play->context) &&
            pixlite_decode_intensity(response, (size_t)bytes, 5, &observed) &&
            pixlite_intensity_matches(&inspection->intensity, &observed, play->intensity_output, release, play->intensity_percent)
            ? PIXLITE_PLAY_VERIFIED : PIXLITE_PLAY_ACCEPTED;
    }
    pixlite_status_t status;
    if (bytes <= 0 || !play->authorized(play->context) || !pixlite_decode_status(response, (size_t)bytes, 5, &status))
        return PIXLITE_PLAY_ACCEPTED;
    if (play->action == PIXLITE_ACTION_FILE && status.has_error && status.error_code == PIXLITE_FILE_NOT_FOUND &&
        strcmp(status.file, play->file) == 0) {
        if (strcmp(strrchr(status.file, '.'), ".scn") == 0) return PIXLITE_PLAY_MEDIA_MISSING;
        const char *item_type = strrchr(status.playlist_item, '.');
        if (item_type && strcmp(item_type, ".scn") == 0) return PIXLITE_PLAY_PLAYLIST_SCENE_MISSING;
        /* A playlist readback without the failed item's name cannot identify the missing file. */
    }
    return (play->action == PIXLITE_ACTION_COLOUR ? pixlite_status_matches_colour(&status, &play->colour) :
        action_matches(&status, play)) ? PIXLITE_PLAY_VERIFIED : PIXLITE_PLAY_ACCEPTED;
}

enum { INSPECT_STATUS = 1, INSPECT_CATALOGUE = 2, INSPECT_STATISTICS = 4, INSPECT_INTENSITY = 8,
    INSPECT_POWER_IDENTITY = 16, INSPECT_POWER = 32, INSPECT_COLOUR = 64 };

static int read_authorized_statistic(esp_http_client_handle_t client, const pixlite_http_session_t *session,
    const pixlite_native_authority_t *authority, const char *request, char *payload)
{
    if (!authority || !board_ethernet_ch390_link_up()) return RESPONSE_FAILED;
    const io_authority_t io = {.authorized = authority->authorized, .context = authority->context};
    return read_https(client, session, request, payload, PIXLITE_STATISTICS_BYTES, &io);
}

static const char catalogue_request[] =
    "{\"req\":\"fileList\",\"id\":2,\"params\":{\"pattern\":[\"*.scn\",\"*.pl\"]}}";
static const char mode_request[] = "{\"req\":\"statusRead\",\"id\":3}";
static const char intensity_request[] = "{\"req\":\"statusRead\",\"id\":3,\"params\":{\"path\":[\"outInt\"]}}";
static const char layout_request[] = "{\"req\":\"configRead\",\"id\":8,\"params\":{\"path\":[\"pix.pixType\",\"pix.colorType\"]}}";
static const char power_request_only[] = "{\"req\":\"statisticRead\",\"id\":7,\"params\":{\"path\":[\"dev.bankVolt\",\"pixPwrOuts\"]}}";

static void statistics_request(char *request, size_t size, bool powered)
{
    snprintf(request, size, "{\"req\":\"statisticRead\",\"id\":6,\"params\":{\"path\":["
        "\"net.ipAddr\",\"net.netmask\",\"net.gateway\",\"dev.temp.current\",\"dev.cpu\","
        "\"eth.extp.linkUp\",\"eth.extp.linkSpeed\",\"eth.extp.linkFullDup\"%s]}}",
        powered ? ",\"dev.bankVolt\",\"pixPwrOuts\"" : "");
}

static int inspection_capacity(unsigned reads)
{
    int capacity = reads & (INSPECT_STATUS | INSPECT_INTENSITY) ? PIXLITE_STATUS_BYTES : RESPONSE_BYTES;
    if ((reads & (INSPECT_STATISTICS | INSPECT_POWER)) && PIXLITE_STATISTICS_BYTES > capacity) capacity = PIXLITE_STATISTICS_BYTES;
    if ((reads & INSPECT_CATALOGUE) && PIXLITE_CATALOGUE_BYTES > capacity) capacity = PIXLITE_CATALOGUE_BYTES;
    return capacity;
}

static int read_ws_text(esp_transport_handle_t ws, char *body, int capacity, int64_t deadline,
    const io_authority_t *authority)
{
    int used = 0, total = 0;
    do {
        const int64_t remaining = deadline - esp_timer_get_time();
        if (remaining <= 0 || !io_allowed(authority)) return RESPONSE_FAILED;
        const int bytes = esp_transport_read(ws, body + used, total ? total - used : capacity,
            (int)((remaining + 999) / 1000));
        if (bytes <= 0 || esp_timer_get_time() >= deadline || !io_allowed(authority)) return RESPONSE_FAILED;
        if (!total) {
            if (esp_transport_ws_get_read_opcode(ws) != WS_TRANSPORT_OPCODES_TEXT ||
                !esp_transport_ws_get_fin_flag(ws)) return RESPONSE_FAILED;
            total = esp_transport_ws_get_read_payload_len(ws);
            if (total > capacity) return RESPONSE_LIMIT;
        }
        if (bytes > total - used) return RESPONSE_FAILED;
        used += bytes;
    } while (used < total);
    return used;
}

/* The SDK masks caller data in place, so pass a writable copy. */
static int read_ws_reply(esp_transport_handle_t ws, const char *request,
    char *body, int capacity, const io_authority_t *authority)
{
    char outgoing[256];
    const int length = (int)strlen(request);
    if (!io_allowed(authority) || length >= sizeof(outgoing)) return RESPONSE_FAILED;
    memcpy(outgoing, request, length);
    const int64_t deadline = esp_timer_get_time() + 1500000;
    if (esp_transport_ws_send_raw(ws, WS_TRANSPORT_OPCODES_FIN | WS_TRANSPORT_OPCODES_TEXT,
            outgoing, length, 1500) != length) return RESPONSE_FAILED;

    // PixLite may send unsolicited notifications before the correlated reply.
    // Keep one deadline and never resend the request while waiting for it.
    for (unsigned frame = 0; frame < 12; ++frame) {
        const int bytes = read_ws_text(ws, body, capacity, deadline, authority);
        if (bytes <= 0 || !pixlite_is_ws_notification(body, (size_t)bytes)) return bytes;
    }
    return RESPONSE_FAILED;
}

/* Keep the MAC check, catalogue, and requested action on one unauthenticated
 * WebSocket. A standalone HTTP response may close after each request. */
static pixlite_verify_result_t inspect_native_ws(const profile_controller_t *controller, struct ifreq *wired,
    const pixlite_version_t *version, unsigned reads, const char *identity_request, bool power_identity,
    char *response, const io_authority_t *authority, pixlite_inspection_t *inspection,
    const pixlite_play_request_t *play, pixlite_play_result_t *outcome)
{
    char path[32];
    snprintf(path, sizeof(path), "/v1.%u?user=oper", (unsigned)version->minor);
    esp_transport_handle_t tcp = esp_transport_tcp_init();
    if (!tcp) return PIXLITE_VERIFY_TRANSPORT;
    esp_transport_tcp_set_interface_name(tcp, wired);
    esp_transport_handle_t ws = esp_transport_ws_init(tcp);
    const esp_transport_ws_config_t config = {.ws_path = path, .propagate_control_frames = true};
    pixlite_verify_result_t result = PIXLITE_VERIFY_TRANSPORT;
    const bool want_catalogue = (reads & INSPECT_CATALOGUE) != 0;
    char *payload = NULL;
    if (!ws || esp_transport_ws_set_config(ws, &config) != ESP_OK || !io_allowed(authority) ||
        esp_transport_connect(ws, controller->ip, 80, 1500) != 0 ||
        esp_transport_ws_get_upgrade_request_status(ws) != 101) goto done;

    int bytes = read_ws_reply(ws, identity_request, response, RESPONSE_BYTES, authority);
    if (bytes <= 0) goto done;
    if (!pixlite_decode_power_identity(response, bytes, 1, controller->mac,
            power_identity ? &inspection->power.capability : NULL)) {
        result = PIXLITE_VERIFY_IDENTITY;
        goto done;
    }
    inspection->version = *version;
    if (version->minor < 7) inspection->power.capability.port_voltage = false;
    if (reads & INSPECT_COLOUR) {
        if (version->minor < 1) { result = PIXLITE_VERIFY_UNSUPPORTED; goto done; }
        bytes = read_ws_reply(ws, layout_request, response, RESPONSE_BYTES, authority);
        if (bytes <= 0) goto done;
        inspection->colour_read = pixlite_decode_colour_layout(response, bytes, 8, &inspection->colour_layout);
        if (!inspection->colour_read) { result = PIXLITE_VERIFY_PROTOCOL; goto done; }
    }
    if (!(reads & (INSPECT_STATUS | INSPECT_CATALOGUE | INSPECT_INTENSITY | INSPECT_STATISTICS | INSPECT_POWER))) {
        result = PIXLITE_VERIFY_OK;
        goto done;
    }
    const int capacity = inspection_capacity(reads);
    payload = malloc((size_t)capacity + 1);
    if (!payload) goto done;
    if (want_catalogue) {
        bytes = read_ws_reply(ws, catalogue_request, payload, PIXLITE_CATALOGUE_BYTES, authority);
        if (bytes == RESPONSE_LIMIT) {
            inspection->catalogue = PIXLITE_CATALOGUE_LIMIT;
            result = PIXLITE_VERIFY_OK;
            goto done;
        }
        if (bytes <= 0) goto done;
        inspection->catalogue = pixlite_decode_catalogue(payload, bytes, 2, &inspection->files);
        if (inspection->catalogue == PIXLITE_CATALOGUE_UNAVAILABLE) {
            result = PIXLITE_VERIFY_PROTOCOL;
            goto done;
        }
        /* A complete catalogue remains useful if the independent mode read fails. */
        result = PIXLITE_VERIFY_OK;
    }
    if (reads & (INSPECT_STATUS | INSPECT_INTENSITY)) {
        const bool full_status = (reads & INSPECT_STATUS) != 0;
        bytes = read_ws_reply(ws, full_status ? mode_request : intensity_request, payload, PIXLITE_STATUS_BYTES, authority);
        if (bytes <= 0) goto done;
        if (reads & INSPECT_INTENSITY) {
            inspection->intensity_read = pixlite_decode_intensity(payload, bytes, 3, &inspection->intensity);
        }
        const bool valid = full_status ? pixlite_decode_status(payload, bytes, 3, &inspection->status) : inspection->intensity_read;
        if (!valid) {
            if (!want_catalogue) result = PIXLITE_VERIFY_PROTOCOL;
            goto done;
        }
        result = PIXLITE_VERIFY_OK;
        if (play) *outcome = apply_action(NULL, NULL, ws, inspection, play, payload);
    }
    if (reads & INSPECT_STATISTICS) {
        const pixlite_power_capability_t capability = inspection->power.capability;
        const bool powered = (reads & INSPECT_POWER) && capability.ports;
        char request[320];
        statistics_request(request, sizeof(request), powered);
        bytes = read_ws_reply(ws, request, payload, PIXLITE_STATISTICS_BYTES, authority);
        inspection->statistics_read = bytes > 0 && pixlite_decode_statistics(payload, bytes, 6, &inspection->statistics);
        inspection->power_read = powered && bytes > 0 &&
            pixlite_decode_power(payload, bytes, 6, &capability, &inspection->power);
    } else if ((reads & INSPECT_POWER) && inspection->power.capability.ports) {
        const pixlite_power_capability_t capability = inspection->power.capability;
        bytes = read_ws_reply(ws, power_request_only, payload, PIXLITE_STATISTICS_BYTES, authority);
        inspection->power_read = bytes > 0 &&
            pixlite_decode_power(payload, bytes, 7, &capability, &inspection->power);
    }
    result = PIXLITE_VERIFY_OK;
done:
    free(payload);
    if (ws) {
        esp_transport_close(ws);
        esp_transport_destroy(ws);
    }
    esp_transport_destroy(tcp);
    return result;
}

static pixlite_verify_result_t inspect_controller(const profile_controller_t *controller,
    const char *token, pixlite_inspection_t *inspection, const pixlite_play_request_t *play,
    pixlite_play_result_t *outcome, const pixlite_native_authority_t *authority,
    unsigned reads)
{
    if (inspection == NULL) return PIXLITE_VERIFY_UNAVAILABLE;
    *inspection = (pixlite_inspection_t){0};
    if (!pixlite_api_ready() || controller == NULL) return PIXLITE_VERIFY_UNAVAILABLE;
    const io_authority_t io = {.authorized = play ? play->authorized : authority ? authority->authorized : NULL,
        .context = play ? play->context : authority ? authority->context : NULL};
    esp_netif_t *interface = esp_netif_get_handle_from_ifkey("ETH_DEF");
    struct ifreq wired = {0};
    if (!board_ethernet_ch390_link_up() || interface == NULL ||
        esp_netif_get_netif_impl_name(interface, wired.ifr_name) != ESP_OK) return PIXLITE_VERIFY_UNAVAILABLE;
    char response[RESPONSE_BYTES + 1];
    pixlite_http_session_t connections = {0};
    esp_http_client_handle_t client = open_client(controller, &wired, "/ver", NULL, &connections);
    if (client == NULL) return PIXLITE_VERIFY_TRANSPORT;
    int bytes = read_https(client, &connections, NULL, response, RESPONSE_BYTES, &io);
    esp_http_client_cleanup(client);
    if (bytes < 0) return PIXLITE_VERIFY_TRANSPORT;
    pixlite_version_t decoded;
    if (!pixlite_decode_version(response, (size_t)bytes, &decoded)) return PIXLITE_VERIFY_PROTOCOL;
    if (decoded.operator_info_available && !decoded.operator_enabled) return PIXLITE_VERIFY_OPERATOR;
    if (decoded.operator_auth_required && !token[0]) return PIXLITE_VERIFY_PASSWORD;
    if (!board_ethernet_ch390_link_up() || (play && !play->authorized(play->context)) ||
        (authority && !authority->authorized(authority->context))) {
        return PIXLITE_VERIFY_UNAVAILABLE;
    }

    const bool power_identity = reads & (INSPECT_POWER_IDENTITY | INSPECT_POWER);
    const char *body = "{\"req\":\"constantRead\",\"id\":1,\"params\":{\"path\":[\"dev.macAddr\",\"dev.prodFamily\"]}}";
    char power_request[224];
    if (power_identity) {
        snprintf(power_request, sizeof(power_request),
            "{\"req\":\"constantRead\",\"id\":1,\"params\":{\"path\":[\"dev.macAddr\",\"dev.prodFamily\","
            "\"dev.prodName\",\"dev.pixPorts\",\"dev.pwrOut\",\"dev.pwrBanksIn\"%s]}}",
            decoded.minor >= 7 ? ",\"dev.pwrPixVolts\"" : "");
        body = power_request;
    }
    /* HTTP can close after every reply. Keep one identity-checked WebSocket
     * for unauthenticated reads and actions. Keep Operator credentials out
     * of the upgrade URL, which the SDK may log on a write error. */
    if (panel_services_http() &&
        decoded.operator_info_available && !decoded.operator_auth_required) {
        return inspect_native_ws(controller, &wired, &decoded, reads, body, power_identity, response, &io,
            inspection, play, outcome);
    }
    char path[10], query[64] = "user=oper";
    snprintf(path, sizeof(path), "/v1.%u/", (unsigned)decoded.minor);
    if (token[0] && (decoded.operator_auth_required || !decoded.operator_info_available)) {
        snprintf(query, sizeof(query), "user=oper&auth=%s", token);
    }
    client = open_client(controller, &wired, path, query, &connections);
    mbedtls_platform_zeroize(query, sizeof(query));
    if (client == NULL) return PIXLITE_VERIFY_TRANSPORT;
    bytes = read_https(client, &connections, body, response, RESPONSE_BYTES, &io);
    pixlite_verify_result_t result = bytes < 0 ? PIXLITE_VERIFY_TRANSPORT : PIXLITE_VERIFY_IDENTITY;
    if (bytes > 0 && pixlite_decode_power_identity(response, (size_t)bytes, 1, controller->mac,
            power_identity ? &inspection->power.capability : NULL)) {
        result = PIXLITE_VERIFY_OK;
        inspection->version = decoded;
        if (decoded.minor < 7) inspection->power.capability.port_voltage = false;
        const size_t limit = inspection_capacity(reads);
        char *payload = malloc(limit + 1);
        bool can_read = payload && board_ethernet_ch390_link_up() && (!authority || authority->authorized(authority->context));
        if (can_read && (reads & INSPECT_COLOUR)) {
            bytes = decoded.minor >= 1 ? read_https(client, &connections, layout_request, payload, RESPONSE_BYTES, &io) : RESPONSE_FAILED;
            inspection->colour_read = bytes > 0 && pixlite_decode_colour_layout(payload, (size_t)bytes, 8, &inspection->colour_layout);
            can_read = inspection->colour_read && current_connection(&connections, connections.opened) &&
                board_ethernet_ch390_link_up() && io_allowed(&io);
        }
        if (can_read && (reads & INSPECT_CATALOGUE)) {
            bytes = read_https(client, &connections, catalogue_request, payload, PIXLITE_CATALOGUE_BYTES, &io);
            if (bytes > 0) inspection->catalogue = pixlite_decode_catalogue(payload, (size_t)bytes, 2, &inspection->files);
            else if (bytes == RESPONSE_LIMIT) inspection->catalogue = PIXLITE_CATALOGUE_LIMIT;
            can_read = bytes > 0 && board_ethernet_ch390_link_up() && (!authority || authority->authorized(authority->context));
        }
        if (can_read && (reads & INSPECT_STATUS)) {
            bytes = read_https(client, &connections, mode_request, payload, PIXLITE_STATUS_BYTES, &io);
            if (bytes > 0) {
                if (pixlite_decode_status(payload, (size_t)bytes, 3, &inspection->status) && play) {
                    *outcome = apply_action(client, &connections, NULL, inspection, play, payload);
                }
                if (reads & INSPECT_INTENSITY) {
                    inspection->intensity_read = pixlite_decode_intensity(payload, (size_t)bytes, 3, &inspection->intensity);
                }
            }
        }
        if (can_read && (reads & INSPECT_INTENSITY) && !(reads & INSPECT_STATUS)) {
            bytes = read_https(client, &connections, intensity_request, payload, PIXLITE_STATUS_BYTES, &io);
            inspection->intensity_read = bytes > 0 && pixlite_decode_intensity(payload, (size_t)bytes, 3, &inspection->intensity);
            if (inspection->intensity_read && play) *outcome = apply_action(client, &connections, NULL, inspection, play, payload);
        }
        if ((reads & INSPECT_STATISTICS) && can_read && bytes > 0 && current_connection(&connections, connections.opened)) {
            const bool powered = (reads & INSPECT_POWER) && inspection->power.capability.ports;
            char request[320];
            statistics_request(request, sizeof(request), powered);
            bytes = read_authorized_statistic(client, &connections, authority, request, payload);
            inspection->statistics_read = bytes > 0 && pixlite_decode_statistics(payload, (size_t)bytes, 6, &inspection->statistics);
            const pixlite_power_capability_t capability = inspection->power.capability;
            inspection->power_read = powered && bytes > 0 && pixlite_decode_power(payload, (size_t)bytes, 6, &capability, &inspection->power);
        }
        if ((reads & INSPECT_POWER) && !(reads & INSPECT_STATISTICS) && can_read &&
            inspection->power.capability.ports && current_connection(&connections, connections.opened)) {
            bytes = read_authorized_statistic(client, &connections, authority, power_request_only, payload);
            const pixlite_power_capability_t capability = inspection->power.capability;
            inspection->power_read = bytes > 0 && pixlite_decode_power(payload, (size_t)bytes, 7, &capability, &inspection->power);
        }
        free(payload);
    }
    esp_http_client_cleanup(client);
    return result;
}

pixlite_verify_result_t pixlite_verify_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection)
{
    if (inspection == NULL) return PIXLITE_VERIFY_UNAVAILABLE;
    *inspection = (pixlite_inspection_t){0};
    if ((authority && (!authority->authorized || !authority->authorized(authority->context))) ||
        !lock_controller(false, authority ? authority->authorized : NULL, authority ? authority->context : NULL))
        return PIXLITE_VERIFY_UNAVAILABLE;
    char token[OPERATOR_TOKEN_BYTES] = {0};
    const pixlite_verify_result_t result = operator_token(password, length, token)
        ? inspect_controller(controller, token, inspection, NULL, NULL, authority,
            INSPECT_CATALOGUE | INSPECT_STATUS | INSPECT_INTENSITY |
                (authority ? INSPECT_STATISTICS | INSPECT_POWER_IDENTITY | INSPECT_POWER : 0)) : PIXLITE_VERIFY_UNAVAILABLE;
    mbedtls_platform_zeroize(token, sizeof(token));
    atomic_flag_clear(&controller_busy);
    return result;
}

static pixlite_verify_result_t verify_control_read(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection, unsigned reads)
{
    if (!inspection) return PIXLITE_VERIFY_UNAVAILABLE;
    *inspection = (pixlite_inspection_t){0};
    if (!controller || !authority || !authority->authorized || !authority->authorized(authority->context) ||
        !lock_controller(false, authority->authorized, authority->context)) return PIXLITE_VERIFY_UNAVAILABLE;
    char token[OPERATOR_TOKEN_BYTES] = {0};
    pixlite_verify_result_t result = operator_token(password, length, token)
        ? inspect_controller(controller, token, inspection, NULL, NULL, authority, reads)
        : PIXLITE_VERIFY_PASSWORD;
    if (result == PIXLITE_VERIFY_OK &&
        ((reads == INSPECT_COLOUR && !inspection->colour_read) ||
         (reads == INSPECT_INTENSITY && !inspection->intensity_read))) result = PIXLITE_VERIFY_PROTOCOL;
    mbedtls_platform_zeroize(token, sizeof(token));
    atomic_flag_clear(&controller_busy);
    return result;
}

pixlite_verify_result_t pixlite_verify_colour_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection)
{
    return verify_control_read(controller, password, length, authority, inspection, INSPECT_COLOUR);
}

pixlite_verify_result_t pixlite_verify_intensity_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection)
{
    return verify_control_read(controller, password, length, authority, inspection, INSPECT_INTENSITY);
}

pixlite_verify_result_t pixlite_arm_native_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection)
{
    if (!inspection) return PIXLITE_VERIFY_UNAVAILABLE;
    *inspection = (pixlite_inspection_t){0};
    if (!pixlite_playback_enabled() || !controller || !authority || !authority->generation ||
        !authority->revision || !authority->authorized || !authority->authorized(authority->context) ||
        !lock_controller(false, authority->authorized, authority->context)) return PIXLITE_VERIFY_UNAVAILABLE;
    prune_native_credentials(authority->revision, authority->generation);
    char token[OPERATOR_TOKEN_BYTES] = {0};
    pixlite_verify_result_t result = length && operator_token(password, length, token)
        ? inspect_controller(controller, token, inspection, NULL, NULL, authority,
            INSPECT_CATALOGUE | INSPECT_STATUS | INSPECT_INTENSITY | INSPECT_STATISTICS | INSPECT_POWER_IDENTITY | INSPECT_POWER)
        : PIXLITE_VERIFY_PASSWORD;
    if (result == PIXLITE_VERIFY_OK) {
        const bool password_used = inspection->version.operator_auth_required || !inspection->version.operator_info_available;
        native_credential_t *entry = password_used && authority->authorized(authority->context)
            ? find_native_credential(controller, true) : NULL;
        if (entry) {
            *entry = (native_credential_t){.revision = authority->revision, .generation = authority->generation,
                .expires = esp_timer_get_time() + NATIVE_CREDENTIAL_US};
            memcpy(entry->mac, controller->mac, sizeof(entry->mac));
            memcpy(entry->ip, controller->ip, sizeof(entry->ip));
            memcpy(entry->token, token, sizeof(entry->token));
            atomic_fetch_add(&native_credential_epoch, 1);
        } else {
            cJSON_Delete(inspection->files);
            *inspection = (pixlite_inspection_t){0};
            result = PIXLITE_VERIFY_UNAVAILABLE;
        }
    }
    mbedtls_platform_zeroize(token, sizeof(token));
    atomic_flag_clear(&controller_busy);
    return result;
}

bool pixlite_playback_enabled(void)
{
#ifdef ADVATEK_PIXLITE_PLAYBACK
    return trusted_ca != NULL;
#else
    return false;
#endif
}

static bool can_start_play(const pixlite_play_request_t *play)
{
    return pixlite_playback_enabled() && play && play->authorized &&
        (play->action != PIXLITE_ACTION_FILE || play->file) &&
        (!is_intensity_action(play->action) ||
            (play->intensity_output < PIXLITE_INTENSITY_OUTPUTS && play->intensity_percent <= 100)) &&
        (play->action != PIXLITE_ACTION_COLOUR || pixlite_valid_colour(&play->colour)) &&
        play->authorized(play->context);
}

static pixlite_play_result_t play_with_token(const profile_controller_t *controller,
    const char *token, const pixlite_play_request_t *play)
{
    /* Both native and web playback hold controller_busy here. The demo writer
       takes the same lock, so an enabled demo cannot send an output command. */
    if (panel_demo_enabled()) return PIXLITE_PLAY_BLOCKED;
    pixlite_inspection_t inspection;
    pixlite_play_result_t result = PIXLITE_PLAY_BLOCKED;
    const unsigned reads = is_intensity_action(play->action) ? INSPECT_INTENSITY :
        INSPECT_STATUS | (play->action == PIXLITE_ACTION_FILE ? INSPECT_CATALOGUE :
            play->action == PIXLITE_ACTION_COLOUR ? INSPECT_COLOUR : 0);
    const pixlite_verify_result_t verified = inspect_controller(controller, token, &inspection, play, &result, NULL, reads);
    cJSON_Delete(inspection.files);
    return verified == PIXLITE_VERIFY_PASSWORD ? PIXLITE_PLAY_PASSWORD : result;
}

pixlite_play_result_t pixlite_play_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_play_request_t *play)
{
    if (!can_start_play(play) || !lock_controller(false, play->authorized, play->context)) return PIXLITE_PLAY_BLOCKED;
    char token[OPERATOR_TOKEN_BYTES] = {0};
    const pixlite_play_result_t result = operator_token(password, length, token)
        ? play_with_token(controller, token, play) : PIXLITE_PLAY_BLOCKED;
    mbedtls_platform_zeroize(token, sizeof(token));
    atomic_flag_clear(&controller_busy);
    return result;
}

typedef struct {
    bool (*authorized)(void *context);
    void *context;
    int64_t expires;
    bool background;
} native_credential_guard_t;

static bool native_credential_authorized(void *context)
{
    const native_credential_guard_t *guard = context;
    return (!guard->background || !atomic_load(&background_revoked)) &&
        esp_timer_get_time() < guard->expires && guard->authorized(guard->context);
}

// The caller owns controller_busy across all rows. Credentials are pruned
// once before starting workers, then read-only until both have finished.
static pixlite_play_result_t play_native_locked(const profile_controller_t *controller,
    const pixlite_play_request_t *play)
{
    if (!can_start_play(play)) return PIXLITE_PLAY_BLOCKED;
    const native_credential_t *entry = find_native_credential(controller, false);
    native_credential_guard_t guard = {.authorized = play->authorized, .context = play->context,
        .expires = entry ? entry->expires : 0};
    pixlite_play_request_t request = *play;
    if (entry) {
        request.authorized = native_credential_authorized;
        request.context = &guard;
    }
    return play_with_token(controller, entry ? entry->token : "", &request);
}

pixlite_play_result_t pixlite_play_native_controller(const profile_controller_t *controller,
    uint32_t revision, unsigned generation, const pixlite_play_request_t *play)
{
    if (!controller || !can_start_play(play) || !lock_controller(false, play->authorized, play->context))
        return PIXLITE_PLAY_BLOCKED;
    prune_native_credentials(revision, generation);
    const pixlite_play_result_t result = play_native_locked(controller, play);
    atomic_flag_clear(&controller_busy);
    return result;
}

typedef struct {
    pixlite_native_row_t *rows;
    size_t count;
    uint32_t revision;
    atomic_uint next;
#ifdef ESP_PLATFORM
    SemaphoreHandle_t done;
#endif
} native_batch_t;

static pg_result_t play_native_step(void *ctx, uint32_t revision, unsigned slot, const pg_action_t *step)
{
    native_batch_t *batch = ctx;
    if (batch->revision != revision || slot >= batch->count || step->step != PG_PLAYBACK) return PG_BLOCKED;
    pixlite_native_row_t *row = &batch->rows[slot];
    row->result = play_native_locked(row->controller, &row->request);
    return row->result == PIXLITE_PLAY_VERIFIED ? PG_CONFIRMED : PG_UNCERTAIN;
}

static void run_native_rows(native_batch_t *batch)
{
    for (;;) {
        const unsigned slot = atomic_fetch_add(&batch->next, 1);
        if (slot >= batch->count) return;
        const pg_action_t action = {(uint16_t)(1u << slot), PG_PLAYBACK, 0};
        pg_report_t report;
        pg_run_resolved(&action, 1, batch->revision, play_native_step, batch, &report);
    }
}

#ifdef ESP_PLATFORM
static void native_partner(void *ctx)
{
    native_batch_t *batch = ctx;
    run_native_rows(batch);
    xSemaphoreGive(batch->done);
    vTaskDelete(NULL);
}
#endif

void pixlite_play_native_batch(pixlite_native_row_t *rows, size_t count, uint32_t revision, unsigned generation)
{
    if (!rows || !count || count > PG_CUE_TARGETS) return;
    for (size_t i = 0; i < count; ++i) rows[i].result = PIXLITE_PLAY_BLOCKED;
    if (!revision) return;
    const pixlite_play_request_t *first = &rows[0].request;
    for (size_t i = 0; i < count; ++i) {
        const profile_controller_t *target = rows[i].controller;
        if (!target || !target->mac[0] || !target->ip[0] ||
            !memchr(target->mac, 0, sizeof(target->mac)) || !memchr(target->ip, 0, sizeof(target->ip)) ||
            rows[i].request.authorized != first->authorized || rows[i].request.context != first->context) return;
        for (size_t j = 0; j < i; ++j) {
            const profile_controller_t *other = rows[j].controller;
            if (!strcasecmp(target->mac, other->mac) || !strcmp(target->ip, other->ip)) return;
        }
    }
    if (!first->authorized || !first->authorized(first->context) ||
        !lock_controller(false, first->authorized, first->context)) return;
    prune_native_credentials(revision, generation);
    native_batch_t batch = {.rows = rows, .count = count, .revision = revision, .next = 0};
#ifdef ESP_PLATFORM
    // At most two in flight. A failed allocation leaves every slot for
    // the caller. The same deadline and revocation checks apply to both.
    if (count > 1 && heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) > 65536) {
        batch.done = xSemaphoreCreateBinary();
        if (batch.done && xTaskCreate(native_partner, "panel-peer", 12288, &batch, 2, NULL) != pdPASS) {
            vSemaphoreDelete(batch.done);
            batch.done = NULL;
        }
    }
#endif
    run_native_rows(&batch);
#ifdef ESP_PLATFORM
    if (batch.done) {
        xSemaphoreTake(batch.done, portMAX_DELAY);
        vSemaphoreDelete(batch.done);
    }
#endif
    atomic_flag_clear(&controller_busy);
}

static pixlite_verify_result_t inspect_native_controller(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, unsigned reads, pixlite_inspection_t *inspection)
{
    *inspection = (pixlite_inspection_t){0};
    if (!pixlite_playback_enabled() || !controller || !authority || !authority->authorized ||
        !authority->authorized(authority->context)) {
        return PIXLITE_VERIFY_UNAVAILABLE;
    }
    if (!lock_controller(authority->background, authority->authorized, authority->context)) {
        return authority->background ? PIXLITE_VERIFY_BUSY : PIXLITE_VERIFY_UNAVAILABLE;
    }
    prune_native_credentials(authority->revision, authority->generation);
    const native_credential_t *entry = find_native_credential(controller, false);
    native_credential_guard_t guard = {.authorized = authority->authorized, .context = authority->context,
        .expires = entry ? entry->expires : INT64_MAX, .background = authority->background};
    pixlite_native_authority_t request = *authority;
    request.authorized = native_credential_authorized;
    request.context = &guard;
    pixlite_verify_result_t result = inspect_controller(controller, entry ? entry->token : "",
        inspection, NULL, NULL, &request, reads);
    if (!request.authorized(request.context)) result = PIXLITE_VERIFY_UNAVAILABLE;
    if (authority->background && atomic_load(&background_revoked)) result = PIXLITE_VERIFY_BUSY;
    atomic_flag_clear(&controller_busy);
    if (authority->background) {
        panel_network_release();
        atomic_store(&background_running, false);
    }
    return result;
}

pixlite_verify_result_t pixlite_read_native_statistics(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_statistics_t *statistics)
{
    if (!statistics) return PIXLITE_VERIFY_UNAVAILABLE;
    *statistics = (pixlite_statistics_t){0};
    pixlite_inspection_t inspection;
    const pixlite_verify_result_t result = inspect_native_controller(controller, authority, INSPECT_STATISTICS, &inspection);
    if (result != PIXLITE_VERIFY_OK) return result;
    if (!inspection.statistics_read) return PIXLITE_VERIFY_PROTOCOL;
    *statistics = inspection.statistics;
    return PIXLITE_VERIFY_OK;
}

pixlite_verify_result_t pixlite_read_native_power(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_power_t *power)
{
    if (!power) return PIXLITE_VERIFY_UNAVAILABLE;
    *power = (pixlite_power_t){0};
    pixlite_inspection_t inspection;
    const pixlite_verify_result_t result = inspect_native_controller(controller, authority, INSPECT_POWER, &inspection);
    if (result != PIXLITE_VERIFY_OK) return result;
    if (!inspection.power.capability.ports) return PIXLITE_VERIFY_UNSUPPORTED;
    if (!inspection.power_read) return PIXLITE_VERIFY_PROTOCOL;
    *power = inspection.power;
    return PIXLITE_VERIFY_OK;
}

pixlite_verify_result_t pixlite_read_native_intensity(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_intensity_t *intensity)
{
    if (!intensity) return PIXLITE_VERIFY_UNAVAILABLE;
    *intensity = (pixlite_intensity_t){0};
    pixlite_inspection_t inspection;
    const pixlite_verify_result_t result = inspect_native_controller(controller, authority, INSPECT_INTENSITY, &inspection);
    if (result != PIXLITE_VERIFY_OK) return result;
    if (!inspection.intensity_read) return PIXLITE_VERIFY_PROTOCOL;
    *intensity = inspection.intensity;
    return PIXLITE_VERIFY_OK;
}

pixlite_verify_result_t pixlite_read_native_status(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_status_t *status)
{
    if (!status) return PIXLITE_VERIFY_UNAVAILABLE;
    *status = (pixlite_status_t){0};
    pixlite_inspection_t inspection;
    const pixlite_verify_result_t result = inspect_native_controller(controller, authority, INSPECT_STATUS, &inspection);
    if (result != PIXLITE_VERIFY_OK) return result;
    if (!inspection.status.mode) return PIXLITE_VERIFY_PROTOCOL;
    *status = inspection.status;
    return PIXLITE_VERIFY_OK;
}

pixlite_verify_result_t pixlite_read_native_colour_layout(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_colour_layout_t *layout)
{
    if (!layout) return PIXLITE_VERIFY_UNAVAILABLE;
    *layout = (pixlite_colour_layout_t){0};
    pixlite_inspection_t inspection;
    const pixlite_verify_result_t result = inspect_native_controller(controller, authority, INSPECT_COLOUR, &inspection);
    if (result != PIXLITE_VERIFY_OK) return result;
    if (inspection.version.minor < 1) return PIXLITE_VERIFY_UNSUPPORTED;
    if (!inspection.colour_read) return PIXLITE_VERIFY_PROTOCOL;
    *layout = inspection.colour_layout;
    return PIXLITE_VERIFY_OK;
}

pixlite_verify_result_t pixlite_read_native_catalogue(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_native_catalogue_t *catalogue)
{
    if (!catalogue) return PIXLITE_VERIFY_UNAVAILABLE;
    catalogue->count = catalogue->hidden_count = 0;
    catalogue->state = PIXLITE_CATALOGUE_UNAVAILABLE;
    catalogue->status = (pixlite_status_t){0};
    catalogue->power = (pixlite_power_capability_t){0};
    pixlite_inspection_t inspection;
    const pixlite_verify_result_t result = inspect_native_controller(controller, authority,
        INSPECT_STATUS | INSPECT_CATALOGUE | INSPECT_POWER_IDENTITY, &inspection);
    if (result == PIXLITE_VERIFY_OK) {
        catalogue->state = inspection.catalogue;
        catalogue->status = inspection.status;
        catalogue->power = inspection.power.capability;
        if (inspection.catalogue == PIXLITE_CATALOGUE_COMPLETE) {
            const cJSON *file;
            cJSON_ArrayForEach(file, inspection.files) {
                const char *name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(file, "name"));
                if (!pixlite_valid_media_name(name) || catalogue->count + catalogue->hidden_count == PIXLITE_MAX_MEDIA) {
                    catalogue->state = PIXLITE_CATALOGUE_UNAVAILABLE;
                    catalogue->count = catalogue->hidden_count = 0;
                    break;
                }
                const bool visible = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(file, "visible"));
                const size_t index = visible ? catalogue->count++ : PIXLITE_MAX_MEDIA - ++catalogue->hidden_count;
                strcpy(catalogue->files[index], name);
            }
        }
    }
    cJSON_Delete(inspection.files);
    return result;
}
