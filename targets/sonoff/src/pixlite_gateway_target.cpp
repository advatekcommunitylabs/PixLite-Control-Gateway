#ifndef FIRMWARE_SAFEBOOT
/* SPDX-License-Identifier: MIT */
#include "pixlite_gateway_target.h"
#include "gateway_release.h"
#include "pixlite_adar.h"
#include "pixlite_zigbee.h"
#include "pixlite_zigbee_event.h"
#include "pixlite_commands.h"
#include "pixlite_osc_udp.h"
#include "pixlite_cue_queue.h"
#include "pixlite_cue_bank.h"
#include "pixlite_cue_receipt.h"
#include "pixlite_target_names.h"
#include "esp_random.h"
#include "esp_heap_caps.h"
#include "pixlite_lan.h"
#include "pixlite_public_ca.h"

#include <atomic>
#include <memory>
#include <new>
#include <stdlib.h>
#include <strings.h>
#include <time.h>

#include <HTTPClient.h>
#include "tasmota_options.h"
#include "WiFiClientSecureLightBearSSL.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "mbedtls/platform_util.h"
#include "nvs.h"

extern "C" {
#include "pixlite_wire.h"
}
#include "pixlite_socket.h"

// The pinned SDK returns FEATURE_UNSUPPORTED for esp_crypto_sha1. Its WS
// codec still compares the server accept value. Supply the required RFC 6455
// digest from the already linked BearSSL library. TLS trust is independent.
#if CONFIG_MBEDTLS_SHA1_C || CONFIG_MBEDTLS_HARDWARE_SHA
#error "Recheck the SDK WebSocket hash provider and remove the linker wrapper"
#endif
extern "C" int __wrap_esp_crypto_sha1(const unsigned char *data, size_t size, unsigned char output[20])
{
    if (!output || (!data && size)) return -1;
    br_sha1_context hash;
    br_sha1_init(&hash);
    br_sha1_update(&hash, data, size);
    br_sha1_out(&hash, output);
    return 0;
}

namespace {
constexpr unsigned kLegacyProfile = 1;
constexpr unsigned kProfile = 2;
constexpr unsigned kLearnedProfile = 3;
constexpr unsigned kMaxDevices = 4;
constexpr unsigned kMaxInputs = 8;
constexpr unsigned kMaxFadeMs = 60000;
constexpr int64_t kDispatchDeadlineUs = 15000000;
// The embedded BearSSL X.509 handshake exceeded the original 8 KiB task stack.
constexpr uint32_t kWorkerStackBytes = 16 * 1024;
constexpr time_t kFirstValidTime = 1767225600; // 2026-01-01 UTC.
// Leave headroom for the command prefix in the overlay's 1536-byte serial buffer.
constexpr size_t kMaxConfig = 1472;
constexpr size_t kCatalogueLimit = 16384; // Keep peak HTTPS and JSON allocations bounded on ESP32.
constexpr const char *kStore = "pixlite-gw";

using pg_sonoff::kControllers;
using pg_sonoff::Receipt;
using pg_sonoff::CueTiming;
using pg_sonoff::Result;

// Preserve the exact layout written by earlier bench firmware.
struct LegacyProfile {
    unsigned schema;
    char host[16];
    char target_mac[13];
    char operator_token[44];
    uint64_t button;
    pg_cue_t cues[3];
    uint32_t osc_sender;
    uint16_t osc_port;
};

enum class Intensity : uint8_t { Keep, Set, Release };
struct Adjustment {
    unsigned playback_fade_ms;
    unsigned intensity_fade_ms;
    unsigned percent;
    Intensity intensity;
};

constexpr unsigned kLegacyGestures = 3;
constexpr const char *gesture_names[] = {"single", "double", "long", "onTwice", "offTwice"};
struct ActionProfile : LegacyProfile {
    pg_cue_t doubles[2];
    Adjustment adjustments[5];
};

struct LearnedDevice {
    uint64_t ieee;
    char name[25];
};

struct LearnedInput {
    unsigned device;
    uint32_t event;
    char name[25];
    pg_cue_t cue;
    Adjustment adjustment;
};

struct Profile : ActionProfile {
    LearnedDevice devices[kMaxDevices];
    LearnedInput inputs[kMaxInputs];
    unsigned device_count, input_count;
};

struct Peer {
    char mac[13], ip[16], name[25], token[44];
};
using Peers = Peer[kControllers - 1];
Peers peers{};
pg_sonoff::PrimaryName primary_name{};

const char *primary_label()
{
    return primary_name.name[0] ? primary_name.name : "Main PixLite";
}

struct Job {
    pg_cue_t cue;
    Adjustment adjustment;
    unsigned configuration;
    int64_t received;
    int64_t deadline;
    uint32_t saved_id = 0;
    uint32_t ticket = 0;
    pg_sonoff::Outcomes outcomes{};
    CueTiming timing{};
};

struct Browse {
    enum State { Idle, Scan, Media, Output, Running, Ready, Failed, Time } state = Idle;
    Profile target{};
    cJSON *items = nullptr;
    int64_t expires = 0;
    bool from_web = false;
    unsigned web_slot = 0;
    unsigned generation = 0;
};

bool browse_pending(Browse::State state)
{
    return state == Browse::Scan || state == Browse::Media || state == Browse::Output;
}

Profile profile{};
using pg_sonoff::Library;
using pg_sonoff::BankSelector;
Library library{};
Receipt receipts[PG_CUE_LIMIT]{};
uint32_t next_ticket = 0;
// RAM only, protected by profile_lock. Count each admission and result
// independently so overlapping cues and repeated presses stay visible.
uint32_t activity = 0;
pg_pending_playback_t pending_playback{};
std::atomic<unsigned> worker_stack_free{0};
std::atomic<unsigned> last_channels{0}, parallel_pairs{0}, peer_stack_free{0};
const char *describe_result(Result status);
bool editing = false, storage_fault = false;
uint32_t session_id = 0;
bool compatible(Profile &candidate, const Library &book);
uint16_t roster()
{
    uint16_t mask = 1;
    for (unsigned i = 1; i < kControllers; ++i)
        if (peers[i-1].mac[0]) mask |= 1u << i;
    return mask;
}

const char *target_mac(unsigned slot) { return slot ? peers[slot-1].mac : profile.target_mac; }

int slot_for(const char *mac)
{
    if (!mac || strlen(mac) != 12) return -1;
    for (unsigned i = 0; i < kControllers; ++i)
        if (!strcasecmp(mac, target_mac(i))) return i;
    return -1;
}

void select_peer(Profile &target, const Peer &peer)
{
    memcpy(target.host, peer.ip, sizeof(peer.ip));
    memcpy(target.target_mac, peer.mac, sizeof(peer.mac));
    memcpy(target.operator_token, peer.token, sizeof(peer.token));
}

Browse browse{};
pg_sonoff_zigbee_state_t zigbee_input{};
struct LearnedFrame {
    uint64_t sender;
    uint32_t event;
    uint8_t transaction;
    int64_t at;
};
LearnedFrame captured_event{}, last_events[kMaxInputs]{};
bool learn_events = false;
int64_t pending_taps[2]{};
unsigned configuration = 0;
SemaphoreHandle_t profile_lock = nullptr;
QueueHandle_t queue = nullptr;
std::atomic<Result> result{Result::Unconfigured};
std::atomic<bool> site_time_ready{false};
br_x509_decoder_context root_decoder{};
br_x509_trust_anchor trust_anchor{};
unsigned char root_subject[512];
bool root_subject_overflow = false;
bool trust_ready = false;

bool still_fresh(const Job &job);

bool copy_string(const cJSON *object, const char *key, char *buffer, size_t size)
{
    const char *value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(object, key));
    if (!value || strlen(value) >= size) return false;
    memcpy(buffer, value, strlen(value) + 1);
    return true;
}

bool ascii_hex(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}

bool valid_token(const char *value)
{
    return strlen(value) == 43 && strspn(value,
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_") == 43;
}

bool read_optional_token(const cJSON *object, Profile &target)
{
    if (!cJSON_GetObjectItemCaseSensitive(object, "token")) return true;
    return copy_string(object, "token", target.operator_token, sizeof(target.operator_token)) &&
        valid_token(target.operator_token);
}

bool use_saved_token_locked(Profile &target)
{
    if (target.operator_token[0]) return true;
    // An omitted token may reuse the existing credential only on this exact
    // endpoint. Changing the address or MAC requires explicit credentials.
    if (profile.schema != kProfile || strcmp(target.host, profile.host) ||
        strcasecmp(target.target_mac, profile.target_mac) || !valid_token(profile.operator_token)) return false;
    memcpy(target.operator_token, profile.operator_token, sizeof(target.operator_token));
    return true;
}

bool read_integer(const cJSON *value, unsigned limit, unsigned &output)
{
    // cJSON clamps valueint at INT32_MAX. Check the range before casting
    // and require the unsigned conversion to preserve every digit.
    if (!cJSON_IsNumber(value) || !(value->valuedouble >= 0 && value->valuedouble <= limit)) return false;
    const auto integer = static_cast<unsigned>(value->valuedouble);
    if (integer != value->valuedouble) return false;
    output = integer;
    return true;
}

pg_cue_t &cue_at(Profile &settings, unsigned index)
{
    return index < kLegacyGestures ? settings.cues[index] : settings.doubles[index - kLegacyGestures];
}

bool assigned(Profile &settings, unsigned index)
{
    return cue_at(settings, index).kind || settings.adjustments[index].intensity != Intensity::Keep;
}

bool has_advanced_actions(const Profile &settings)
{
    if (settings.doubles[0].kind || settings.doubles[1].kind) return true;
    for (const auto &adjustment : settings.adjustments) {
        if (adjustment.intensity != Intensity::Keep || adjustment.playback_fade_ms) return true;
    }
    return false;
}

bool read_name(const cJSON *entry, char (&name)[25])
{
    if (!copy_string(entry, "n", name, sizeof(name)) || !name[0]) return false;
    for (unsigned char byte : name) if (byte && (byte < 32 || byte == 127)) return false;
    return name[0] != ' ' && name[strlen(name) - 1] != ' ';
}

bool read_cue(const cJSON *object, const char *name, pg_cue_t &cue, Adjustment &adjustment)
{
    const cJSON *value = cJSON_GetObjectItemCaseSensitive(object, name);
    if (!value) return true; // Unmapped gestures are inert.
    const char *kind = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(value, "kind"));
    if (!kind) return false;
    if (strcmp(kind, "blank") == 0) cue.kind = PG_CUE_BLANK;
    else if (strcmp(kind, "live") == 0) cue.kind = PG_CUE_LIVE;
    else if (strcmp(kind, "file") == 0) {
        const cJSON *loop = cJSON_GetObjectItemCaseSensitive(value, "loop");
        if ((loop && !cJSON_IsBool(loop)) ||
            !copy_string(value, "file", cue.filename, sizeof(cue.filename)) ||
            !pixlite_valid_media_name(cue.filename)) return false;
        cue.loop = cJSON_IsTrue(loop);
        cue.kind = PG_CUE_FILE;
    } else if (strcmp(kind, "intensity") != 0) return false;
    const cJSON *fade = cJSON_GetObjectItemCaseSensitive(value, "fadeMs");
    if (fade && (!cue.kind || !read_integer(fade, kMaxFadeMs, adjustment.playback_fade_ms))) return false;
    const cJSON *intensity = cJSON_GetObjectItemCaseSensitive(value, "intensity");
    if (!intensity) return cue.kind != PG_CUE_NONE;
    const char *operation = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(intensity, "kind"));
    const cJSON *percent = cJSON_GetObjectItemCaseSensitive(intensity, "percent");
    fade = cJSON_GetObjectItemCaseSensitive(intensity, "fadeMs");
    if (!operation) return false;
    if (strcmp(operation, "release") == 0 && !percent && !fade) {
        adjustment.intensity = Intensity::Release;
        return true;
    }
    if (strcmp(operation, "set") != 0 || !read_integer(percent, 100, adjustment.percent) ||
        (fade && !read_integer(fade, kMaxFadeMs, adjustment.intensity_fade_ms))) return false;
    adjustment.intensity = Intensity::Set;
    return true;
}

bool decode_profile(const cJSON *object, Profile *decoded)
{
    in_addr address{};
    char ieee[17]{};
    if (!cJSON_IsObject(object) || !copy_string(object, "target", decoded->host, sizeof(decoded->host)) ||
        inet_pton(AF_INET, decoded->host, &address) != 1 || address.s_addr == 0 ||
        !copy_string(object, "mac", decoded->target_mac, sizeof(decoded->target_mac)) ||
        strlen(decoded->target_mac) != 12 ||
        !read_optional_token(object, *decoded)) return false;
    for (char c : decoded->target_mac) if (c && !ascii_hex(c)) return false;
    if (cJSON_GetObjectItemCaseSensitive(object, "button")) {
        if (!copy_string(object, "button", ieee, sizeof(ieee)) || strlen(ieee) != 16) return false;
        for (char c : ieee) if (c && !ascii_hex(c)) return false;
        decoded->button = strtoull(ieee, nullptr, 16);
        if (!decoded->button) return false;
    }
    for (unsigned i = 0; i < sizeof(gesture_names) / sizeof(*gesture_names); ++i) {
        if (!read_cue(object, gesture_names[i], cue_at(*decoded, i), decoded->adjustments[i])) return false;
        if (i >= kLegacyGestures && !decoded->button && assigned(*decoded, i)) return false;
    }
    const cJSON *osc = cJSON_GetObjectItemCaseSensitive(object, "osc");
    if (osc) {
        const cJSON *port = cJSON_GetObjectItemCaseSensitive(osc, "port");
        char sender[16]{};
        if (!cJSON_IsNumber(port) || port->valuedouble < 1024 || port->valuedouble > 65535 ||
            static_cast<int>(port->valuedouble) != port->valuedouble ||
            !copy_string(osc, "sender", sender, sizeof(sender)) ||
            inet_pton(AF_INET, sender, &address) != 1 || !address.s_addr) return false;
        decoded->osc_sender = address.s_addr;
        decoded->osc_port = static_cast<uint16_t>(port->valuedouble);
    }
    const cJSON *devices = cJSON_GetObjectItemCaseSensitive(object, "devices");
    const cJSON *inputs = cJSON_GetObjectItemCaseSensitive(object, "inputs");
    if (devices || inputs) {
        if (!cJSON_IsArray(devices) || !cJSON_IsArray(inputs) ||
            cJSON_GetArraySize(devices) > kMaxDevices || cJSON_GetArraySize(inputs) > kMaxInputs) return false;
        cJSON *entry;
        cJSON_ArrayForEach(entry, devices) {
            auto &device = decoded->devices[decoded->device_count];
            if (!read_name(entry, device.name) || !copy_string(entry, "id", ieee, sizeof(ieee)) ||
                strlen(ieee) != 16) return false;
            for (char c : ieee) if (c && !ascii_hex(c)) return false;
            device.ieee = strtoull(ieee, nullptr, 16);
            // A device has one source of Zigbee actions. OSC keeps its own aliases.
            if (!device.ieee || device.ieee == decoded->button) return false;
            for (unsigned i = 0; i < decoded->device_count; ++i) {
                if (decoded->devices[i].ieee == device.ieee) return false;
            }
            ++decoded->device_count;
        }
        cJSON_ArrayForEach(entry, inputs) {
            auto &input = decoded->inputs[decoded->input_count];
            const cJSON *event = cJSON_GetObjectItemCaseSensitive(entry, "e");
            if (!decoded->device_count || !read_name(entry, input.name) ||
                !read_integer(cJSON_GetObjectItemCaseSensitive(entry, "d"), decoded->device_count - 1, input.device) ||
                !cJSON_IsNumber(event) || !(event->valuedouble >= 1 && event->valuedouble <= UINT32_MAX) ||
                !read_cue(entry, "a", input.cue, input.adjustment)) return false;
            input.event = static_cast<uint32_t>(event->valuedouble);
            if (input.event != event->valuedouble || !pg_zigbee_valid_event(input.event)) return false;
            for (unsigned i = 0; i < decoded->input_count; ++i) {
                if (decoded->inputs[i].device == input.device && decoded->inputs[i].event == input.event) return false;
            }
            ++decoded->input_count;
        }
    }
    if (!decoded->button && !decoded->osc_port && !decoded->device_count) return false;
    if (!decoded->button && !decoded->osc_port &&
        (assigned(*decoded, 0) || assigned(*decoded, 1) || assigned(*decoded, 2))) return false;
    decoded->schema = kProfile;
    return true;
}

bool describe_cue(cJSON *settings, const char *gesture, const pg_cue_t &cue, const Adjustment &adjustment)
{
    if (!cue.kind && adjustment.intensity == Intensity::Keep) return true;
    const char *action = cue.kind == PG_CUE_FILE ? "file" : cue.kind == PG_CUE_BLANK ? "blank" :
        cue.kind == PG_CUE_LIVE ? "live" : "intensity";
    cJSON *entry = cJSON_AddObjectToObject(settings, gesture);
    if (!entry || !cJSON_AddStringToObject(entry, "kind", action) ||
        (cue.kind == PG_CUE_FILE && (!cJSON_AddStringToObject(entry, "file", cue.filename) ||
                                    !cJSON_AddBoolToObject(entry, "loop", cue.loop))) ||
        (adjustment.playback_fade_ms && !cJSON_AddNumberToObject(entry, "fadeMs", adjustment.playback_fade_ms))) return false;
    if (adjustment.intensity == Intensity::Keep) return true;
    cJSON *intensity = cJSON_AddObjectToObject(entry, "intensity");
    const bool release = adjustment.intensity == Intensity::Release;
    return intensity && cJSON_AddStringToObject(intensity, "kind", release ? "release" : "set") &&
        (release || (cJSON_AddNumberToObject(intensity, "percent", adjustment.percent) &&
            (!adjustment.intensity_fade_ms || cJSON_AddNumberToObject(intensity, "fadeMs", adjustment.intensity_fade_ms))));
}

// Above INT32_MAX cJSON falls back to %g. This firmware omits float
// formatting and would emit *float*, breaking the entire HTTP response.
// Only these locally formatted digits may enter the JSON as a raw number.
bool add_uint32(cJSON *object, const char *key, uint32_t value)
{
    char digits[11];
    const int size = snprintf(digits, sizeof(digits), "%lu", static_cast<unsigned long>(value));
    return size > 0 && size < static_cast<int>(sizeof(digits)) && cJSON_AddRawToObject(object, key, digits);
}

bool describe_profile_locked(cJSON *state, bool activity = false)
{
    if (profile.schema != kProfile) return cJSON_AddNullToObject(state, "profile") != nullptr;
    cJSON *settings = cJSON_AddObjectToObject(state, "profile");
    if (!settings || !cJSON_AddStringToObject(settings, "target", profile.host) ||
        !cJSON_AddStringToObject(settings, "mac", profile.target_mac)) return false;
    if (profile.button) {
        char ieee[17];
        snprintf(ieee, sizeof(ieee), "%016" PRIX64, profile.button);
        if (!cJSON_AddStringToObject(settings, "button", ieee)) return false;
    }
    if (profile.osc_port) {
        const in_addr address{profile.osc_sender};
        char sender[INET_ADDRSTRLEN];
        cJSON *osc = cJSON_AddObjectToObject(settings, "osc");
        if (!osc || !inet_ntop(AF_INET, &address, sender, sizeof(sender)) ||
            !cJSON_AddStringToObject(osc, "sender", sender) || !cJSON_AddNumberToObject(osc, "port", profile.osc_port)) return false;
    }
    for (unsigned i = 0; i < sizeof(gesture_names) / sizeof(*gesture_names); ++i) {
        if (!describe_cue(settings, gesture_names[i], cue_at(profile, i), profile.adjustments[i])) return false;
    }
    if (profile.device_count) {
        cJSON *devices = cJSON_AddArrayToObject(settings, "devices");
        cJSON *inputs = cJSON_AddArrayToObject(settings, "inputs");
        if (!devices || !inputs) return false;
        for (unsigned i = 0; i < profile.device_count; ++i) {
            cJSON *entry = cJSON_CreateObject();
            if (!entry || !cJSON_AddItemToArray(devices, entry)) { cJSON_Delete(entry); return false; }
            char ieee[17];
            snprintf(ieee, sizeof(ieee), "%016" PRIX64, profile.devices[i].ieee);
            if (!cJSON_AddStringToObject(entry, "id", ieee) || !cJSON_AddStringToObject(entry, "n", profile.devices[i].name)) return false;
        }
        for (unsigned i = 0; i < profile.input_count; ++i) {
            const auto &input = profile.inputs[i];
            cJSON *entry = cJSON_CreateObject();
            if (!entry || !cJSON_AddItemToArray(inputs, entry)) { cJSON_Delete(entry); return false; }
            if (!cJSON_AddNumberToObject(entry, "d", input.device) ||
                // The high byte stores the endpoint. 128 through 240 set bit 31.
                !add_uint32(entry, "e", input.event) ||
                !cJSON_AddStringToObject(entry, "n", input.name) ||
                !describe_cue(entry, "a", input.cue, input.adjustment)) return false;
            // Activity belongs to the Ethernet snapshot, never a USB backup.
            // A matched press proves reception, not pairing or cue success.
            if (activity && last_events[i].at && !cJSON_AddTrueToObject(entry, "seen")) return false;
        }
    }
    return true;
}

// A learned binding follows its IEEE address and event even if the USB editor
// reorders the named devices. A legacy USB action must be unassigned first.
int input_index(const Profile &settings, const pg_saved_cue_t &item)
{
    for (unsigned i = 0; i < settings.input_count; ++i) {
        const auto &input = settings.inputs[i];
        if (input.device < settings.device_count && input.event == item.event &&
            settings.devices[input.device].ieee == item.device) return i;
    }
    return -1;
}

bool compatible(Profile &candidate, const Library &book)
{
    if (!pg_valid_outputs(&book.store, &book.tail.extra)) return false;
    const uint16_t mask = referenced(book);
    if (mask & ~roster()) return false;
    for (unsigned i = 1; i < kControllers; ++i) {
        const Peer &peer = peers[i-1];
        if (peer.mac[0] && (candidate.schema != kProfile || !strcasecmp(peer.mac, candidate.target_mac) ||
            !strcmp(peer.ip, candidate.host))) return false;
        if ((mask & (1u << i)) && strncasecmp(book.tail.mac[i-1], peer.mac, sizeof(peer.mac))) return false;
    }
    for (unsigned i = 0; i < book.tail.extra.count; ++i) {
        const auto &row = book.tail.extra.rows[i];
        if (row.playback == PG_CUE_FILE && !pixlite_valid_media_name(row.file)) return false;
    }
    if (!book.store.count) return true;
    if (candidate.schema != kProfile || !memchr(book.mac, 0, sizeof(book.mac)) ||
        strcasecmp(candidate.target_mac, book.mac)) return false;
    for (unsigned i = 0; i < book.store.count; ++i) {
        const auto &item = book.store.items[i];
        if (item.playback == PG_CUE_FILE && !pixlite_valid_media_name(item.file)) return false;
        if (item.osc && (!candidate.osc_port ||
            (item.osc <= kLegacyGestures && assigned(candidate, item.osc - 1)))) return false;
        if (item.device) {
            const int index = input_index(candidate, item);
            if (index < 0 || item.device == candidate.button || !pg_zigbee_valid_event(item.event)) return false;
            const auto &input = candidate.inputs[index];
            if (input.cue.kind || input.adjustment.intensity != Intensity::Keep) return false;
        }
    }
    return true;
}

// Keep the original wire size for small rosters, including after a
// larger one is cleared. Slots are stable and can have holes.
bool persist_peers(const Peers &draft, Peers &check, bool &full)
{
    size_t bytes = 3 * sizeof(Peer);
    for (unsigned i = 3; i < kControllers - 1; ++i)
        if (draft[i].mac[0]) bytes = sizeof(Peers);
    return pg_sonoff::persist_record(kStore, "peers", draft, check, full, bytes);
}

bool valid_peers(const Peers &list)
{
    for (unsigned i = 0; i < kControllers-1; ++i) {
        const auto &peer = list[i];
        if (!peer.mac[0]) continue;
        in_addr ip{};
        if (profile.schema != kProfile || peer.mac[12] || strlen(peer.mac) != 12 ||
            strspn(peer.mac, "0123456789ABCDEFabcdef") != 12 || peer.ip[15] ||
            inet_pton(AF_INET, peer.ip, &ip) != 1 || !ip.s_addr ||
            !peer.name[0] || peer.name[24] || peer.token[43] || !valid_token(peer.token) ||
            !strcasecmp(peer.mac, profile.target_mac) || !strcmp(peer.ip, profile.host)) return false;
        for (unsigned j = 0; j < i; ++j)
            if (!strcasecmp(list[j].mac, peer.mac) || !strcmp(list[j].ip, peer.ip)) return false;
    }
    return true;
}

// Serialize only public identity data. Neither API returns the stored tokens.
bool describe_peers(cJSON *state)
{
    cJSON *rows = cJSON_AddArrayToObject(state, "peers");
    if (!rows) return false;
    for (const auto &peer : peers) {
        if (!peer.mac[0]) continue;
        cJSON *row = cJSON_CreateObject();
        if (!row || !cJSON_AddItemToArray(rows, row)) { cJSON_Delete(row); return false; }
        if (!cJSON_AddStringToObject(row, "mac", peer.mac) ||
            !cJSON_AddStringToObject(row, "ip", peer.ip) ||
            !cJSON_AddStringToObject(row, "name", peer.name)) return false;
    }
    return true;
}

bool update_peer_locked(cJSON *request, Peers &draft)
{
    if (storage_fault || editing || profile.schema != kProfile) return false;
    char mac[13]{};
    if (!copy_string(request, "mac", mac, sizeof(mac)) || strlen(mac) != 12) return false;
    for (char &c : mac) if (c >= 'a' && c <= 'f') c -= 'a' - 'A';
    int slot = slot_for(mac);
    if (slot == 0) return false;
    memcpy(draft, peers, sizeof(peers));
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(request, "remove"))) {
        if (slot < 1 || (referenced(library) & (1u << slot))) return false;
        draft[slot-1] = {};
    } else {
        if (slot < 0) for (unsigned i = 1; i < kControllers; ++i)
            if (!draft[i-1].mac[0]) { slot = i; break; }
        if (slot < 1) return false;
        auto &entry = draft[slot-1];
        entry = {};
        memcpy(entry.mac, mac, sizeof(mac));
        if (!read_name(request, entry.name) || !copy_string(request, "ip", entry.ip, sizeof(entry.ip)) ||
            !copy_string(request, "token", entry.token, sizeof(entry.token))) return false;
    }
    return valid_peers(draft);
}

// Called with profile_lock held. Reserve the writers while NVS runs, but
// let existing cues and the radio keep using the unchanged target data.
// Comparing the old label catches concurrent edits without invalidating
// queued playback, the cue revision, or a different controller's rename.
int rename_locked(cJSON *request)
{
    char mac[13]{}, previous[25]{}, name[25]{};
    if (!copy_string(request, "mac", mac, sizeof(mac)) ||
        !copy_string(request, "previous", previous, sizeof(previous)) ||
        !read_name(request, name) || !pg_sonoff::valid_target_name(name)) return 400;
    const int slot = slot_for(mac);
    if (slot < 0) return 409;
    const char *old = slot ? peers[slot-1].name : primary_label();
    if (strcmp(old, previous)) return 409;
    if (!strcmp(old, name)) return 200;

    bool full = false, saved;
    editing = true;
    if (slot == 0) {
        pg_sonoff::PrimaryName draft{}, check{};
        memcpy(draft.mac, profile.target_mac, sizeof(draft.mac));
        memcpy(draft.name, name, sizeof(name));
        xSemaphoreGive(profile_lock);
        saved = pg_sonoff::persist_record(kStore, pg_sonoff::kPrimaryKey, draft, check, full);
        xSemaphoreTake(profile_lock, portMAX_DELAY);
        if (saved) primary_name = check;
    } else {
        // The USB peer record already has a name field. Never accept an IP,
        // replacement MAC or credential from a label-only request.
        static Peers draft{}, check{};
        memcpy(draft, peers, sizeof(peers));
        memcpy(draft[slot-1].name, name, sizeof(name));
        xSemaphoreGive(profile_lock);
        saved = persist_peers(draft, check, full);
        xSemaphoreTake(profile_lock, portMAX_DELAY);
        if (saved) memcpy(peers[slot-1].name, check[slot-1].name, sizeof(name));
        mbedtls_platform_zeroize(draft, sizeof(draft));
        mbedtls_platform_zeroize(check, sizeof(check));
    }
    if (saved) ++activity;
    else if (!full) storage_fault = true;
    editing = false;
    return saved ? 200 : full ? 507 : 503;
}

bool decode_action(cJSON *row, pg_saved_cue_t &item, bool single)
{
    pg_cue_t cue{};
    Adjustment adjustment{};
    const auto *mac = cJSON_GetObjectItemCaseSensitive(row, "mac");
    const int slot = single && !mac ? 0 : slot_for(cJSON_GetStringValue(mac));
    if (slot < 0 || !read_cue(row, "action", cue, adjustment)) return false;
    item.targets = 1u << slot;
    item.playback = cue.kind;
    item.loop = cue.loop;
    memcpy(item.file, cue.filename, sizeof(item.file));
    item.fade_ms = adjustment.playback_fade_ms;
    item.level = static_cast<uint8_t>(adjustment.intensity);
    item.percent = adjustment.percent;
    item.level_ms = adjustment.intensity_fade_ms;
    return true;
}

bool prepare_library(cJSON *request, Library &draft, unsigned id, bool remove)
{
    pg_saved_cue_t item{};
    pg_output_t more[kControllers-1]{};
    unsigned count = 0;
    if (!remove) {
        unsigned osc, input;
        if (!read_name(request, item.name) ||
            !read_integer(cJSON_GetObjectItemCaseSensitive(request, "osc"), PG_CUE_LIMIT, osc) ||
            !read_integer(cJSON_GetObjectItemCaseSensitive(request, "input"), profile.input_count, input)) return false;
        item.osc = osc;
        if (input) {
            const auto &binding = profile.inputs[input-1];
            if (binding.device >= profile.device_count) return false;
            item.device = profile.devices[binding.device].ieee;
            item.event = binding.event;
        }
        cJSON *rows = cJSON_GetObjectItemCaseSensitive(request, "actions");
        if (!rows) {
            // A stale single-target editor must not collapse a multi-target cue.
            if (id) {
                const auto *old = pg_resolve(&library.store, PG_WEB, id, 0);
                if (!old || old->targets != 1 || library.pages[old-library.store.items].targets) return false;
                for (unsigned i = 0; i < library.tail.extra.count; ++i)
                    if (library.tail.extra.rows[i].id == id) return false;
            }
            if (!decode_action(request, item, true)) return false;
        } else {
            if (cJSON_GetObjectItemCaseSensitive(request, "action") || !cJSON_IsArray(rows) ||
                !rows->child || cJSON_GetArraySize(rows) > kControllers ||
                !decode_action(rows->child, item, false)) return false;
            for (cJSON *row = rows->child->next; row; row = row->next) {
                pg_saved_cue_t next{};
                if (!decode_action(row, next, false)) return false;
                more[count++] = pg_output(&next);
            }
        }
    }
    if (!pg_prepare_store(&library.store, &draft.store, library.store.revision, id, remove ? nullptr : &item))
        return false;
    // Only the edited cue needs scratch rows. Copy untouched pages directly
    // from their previous bank by stable id, even when a delete shifted them.
    draft.changed = id ? id : draft.store.revision;
    draft.tail.extra.count = count;
    for (unsigned i=0; i<count; ++i) {
        more[i].id = draft.changed;
        draft.tail.extra.rows[i] = more[i];
    }
    memcpy(draft.mac, profile.target_mac, sizeof(profile.target_mac));
    for (unsigned i = 1; i < kControllers; ++i)
        memcpy(draft.tail.mac[i-1], peers[i-1].mac, sizeof(peers[i-1].mac));
    return compatible(profile, draft);
}

bool describe_output(cJSON *rows, const pg_output_t &out, const Receipt &seen)
{
    for (unsigned i = 0; i < kControllers; ++i) {
        if (!(out.targets & (1u << i))) continue;
        cJSON *row = cJSON_CreateObject();
        if (!row || !cJSON_AddItemToArray(rows, row)) { cJSON_Delete(row); return false; }
        pg_cue_t cue{};
        cue.kind = static_cast<pg_cue_kind_t>(out.playback);
        cue.loop = out.loop;
        memcpy(cue.filename, out.file, sizeof(out.file));
        const Adjustment adjustment{out.fade_ms, out.level_ms, out.percent, static_cast<Intensity>(out.level)};
        if (!cJSON_AddStringToObject(row, "mac", target_mac(i)) ||
            !describe_cue(row, "action", cue, adjustment)) return false;
        if (seen.ticket && seen.outcomes[i] != Result::NotRun &&
            !cJSON_AddStringToObject(row, "result", describe_result(seen.outcomes[i]))) return false;
    }
    return true;
}

bool describe_item(const pg_saved_cue_t &item, cJSON *entry)
{
    const auto &seen = receipts[&item - library.store.items];
    if (seen.ticket && (!cJSON_AddStringToObject(entry, "last", describe_result(seen.status)) ||
        !cJSON_AddStringToObject(entry, "source", seen.source == PG_ZIGBEE ? "Zigbee" :
            seen.source == PG_OSC ? "OSC" : "Web") || !add_uint32(entry, "ticket", seen.ticket))) return false;
    cJSON *rows = cJSON_AddArrayToObject(entry, "actions");
    std::unique_ptr<pg_plan_t> plan(new (std::nothrow) pg_plan_t{});
    if (!rows || !plan || !capture(library,item.id,*plan)) return false;
    for (unsigned i=0; i<plan->count; ++i)
        if (!describe_output(rows,plan->rows[i],seen)) return false;
    return add_uint32(entry, "id", item.id) &&
        cJSON_AddStringToObject(entry, "n", item.name) &&
        cJSON_AddNumberToObject(entry, "osc", item.osc) &&
        cJSON_AddNumberToObject(entry, "input", input_index(profile, item) + 1);
}

bool store_profile_locked(Profile &updated)
{
    nvs_handle_t nvs;
    if (editing || storage_fault || !compatible(updated, library) ||
        nvs_open(kStore, NVS_READWRITE, &nvs) != ESP_OK) return false;
    const bool clearing = updated.schema != kProfile;
    // Remove an old nickname before forgetting or replacing the primary.
    // An interrupted change may lose a cosmetic label, never transfer it.
    if (clearing || (primary_name.name[0] && !primary_name.matches(updated.target_mac))) {
        const auto erased = nvs_erase_key(nvs, pg_sonoff::kPrimaryKey);
        if (erased != ESP_ERR_NVS_NOT_FOUND && (erased != ESP_OK || nvs_commit(nvs) != ESP_OK)) {
            nvs_close(nvs);
            return false;
        }
        primary_name = {};
    }
    LegacyProfile legacy = static_cast<const LegacyProfile &>(updated);
    legacy.schema = kLegacyProfile;
    // Keep basic profiles readable by the earlier firmware and recovery slot.
    if (updated.device_count) updated.schema = kLearnedProfile;
    const esp_err_t written = clearing ? nvs_erase_key(nvs, "profile") :
        updated.device_count ? nvs_set_blob(nvs, "profile", &updated, sizeof(updated)) :
        has_advanced_actions(updated) ? nvs_set_blob(nvs, "profile", static_cast<const ActionProfile *>(&updated), sizeof(ActionProfile)) :
        nvs_set_blob(nvs, "profile", &legacy, sizeof(legacy));
    if (updated.device_count) updated.schema = kProfile;
    mbedtls_platform_zeroize(&legacy, sizeof(legacy));
    const bool saved = clearing && written == ESP_ERR_NVS_NOT_FOUND ? true : written == ESP_OK && nvs_commit(nvs) == ESP_OK;
    nvs_close(nvs);
    if (saved) {
        profile = updated;
        memset(last_events, 0, sizeof(last_events));
        pending_taps[0] = pending_taps[1] = 0;
        memset(receipts, 0, sizeof(receipts));
        ++configuration;
        if (queue) xQueueReset(queue);
        if (clearing) zigbee_input = {};
        result = clearing ? Result::Unconfigured : Result::Saved;
    }
    return saved;
}

bool wired_interface(uint32_t *address)
{
    esp_netif_t *interface = esp_netif_get_handle_from_ifkey("ETH_DEF");
    esp_netif_ip_info_t info{};
    if (!interface || !esp_netif_is_netif_up(interface) ||
        esp_netif_get_ip_info(interface, &info) != ESP_OK || !info.ip.addr) return false;
    *address = info.ip.addr;
    return true;
}

void append_root_subject(void *, const void *data, size_t length)
{
    if (root_subject_overflow || length > sizeof(root_subject) - trust_anchor.dn.len) {
        root_subject_overflow = true;
        return;
    }
    memcpy(root_subject + trust_anchor.dn.len, data, length);
    trust_anchor.dn.len += length;
}

class WiredController final : public BearSSL::WiFiClientSecure_light {
public:
    WiredController(const char *mac, uint32_t local, int receive = 8192)
        : WiFiClientSecure_light(receive, 1024), local_(local)
    {
        // A successful chain must also identify this exact controller MAC.
        setTrustAnchor(&trust_anchor, 1);
        setDomainName(mac);
        setECDSA(true);
        // The site's Mk3 controllers support P-256 key exchange. It avoids
        // repeated software P-521 handshakes on the ESP32. X.509 still uses
        // the full verifier with the established trust anchor and MAC.
        setKeyExchange(&br_ec_p256_m15);
    }

    int connect(const char *host, uint16_t port, int32_t timeout) override
    {
        IPAddress remote;
        if (!remote.fromString(host)) return 0;
        const bool connected = WiFiClientSecure_light::connect(remote, port, timeout);
        vTaskDelay(1);
        if (!connected) return 0;
        if (localIP() == IPAddress(local_)) return 1;
        stop();
        return 0;
    }

    void watch(const Job *job, bool *submitted)
    {
        job_ = job;
        submitted_ = submitted;
    }

    size_t write(const uint8_t *data, size_t length) override
    {
        if (length && submitted_ && !*submitted_) {
            // The handshake may have outlasted the cue or commissioning revision.
            if (job_ && !still_fresh(*job_)) return 0;
            // Once the request reaches TLS, resolve any ambiguity by readback.
            *submitted_ = true;
        }
        return WiFiClientSecure_light::write(data, length);
    }

private:
    uint32_t local_;
    const Job *job_ = nullptr;
    bool *submitted_ = nullptr;
};

class BoundedBody final : public Stream {
public:
    BoundedBody(char *output, size_t limit) : output_(output), limit_(limit) {}
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
    size_t write(uint8_t byte) override { return write(&byte, 1); }
    size_t write(const uint8_t *data, size_t length) override
    {
        if (length > limit_ - size) return 0;
        memcpy(output_ + size, data, length);
        size += length;
        return length;
    }
    size_t size = 0;

private:
    char *output_;
    size_t limit_;
};

// Negotiate the API version and check the Operator policy over HTTPS
// before transmitting credentials on a new connection.
int read_version(const Profile &target, char *output, size_t limit)
{
    uint32_t wired_ip = 0;
    if (!trust_ready || !wired_interface(&wired_ip)) return -1;
    // Version bodies are capped at 4096 bytes. Budget TLS record memory
    // separately from the message assembled across records.
    WiredController client(target.target_mac, wired_ip, 4096);
    HTTPClient http;
    // The Arduino HTTPS flag selects its disabled native TLS implementation.
    // This overload uses our BearSSL transport.
    if (!http.begin(client, target.host, 4443, "/ver", false)) return -1;
    http.setReuse(false);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    http.setConnectTimeout(1400);
    http.setTimeout(1400);
    const int status = http.GET();
    const int declared = http.getSize();
    if (status != HTTP_CODE_OK || (declared > 0 && size_t(declared) > limit)) return -1;
    BoundedBody response(output, limit);
    const int copied = http.writeToStream(&response);
    if (copied <= 0 || response.size != size_t(copied) || (declared >= 0 && declared != copied)) return -1;
    output[response.size] = 0;
    return copied;
}

bool still_fresh(const Job &job)
{
    if (esp_timer_get_time() >= job.deadline) return false;
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    const bool valid = job.configuration == configuration;
    xSemaphoreGive(profile_lock);
    return valid;
}

// Keep a single verified connection for the identity check, media list,
// action and independent status read. Never share it between controllers.
class OperatorChannel {
public:
    OperatorChannel(const Profile &target, uint32_t address, unsigned revision)
        : client_(target.target_mac, address), socket_(client_)
    {
        // The worker wipes its profile after every job. Never retain that
        // pointer or copy the Operator token into a reusable session key.
        memcpy(key_.host, target.host, sizeof(key_.host));
        memcpy(key_.mac, target.target_mac, sizeof(key_.mac));
        key_.local = address;
        key_.revision = revision;
    }

    bool matches(const Profile &target, uint32_t address, unsigned revision)
    {
        return pg_same_connection(&key_, revision, address, target.host, target.target_mac,
                                  esp_timer_get_time()) && client_.connected();
    }

    bool open(unsigned minor, const char *token)
    {
        if (!key_.local || !trust_ready || !site_time_ready) return false;
        char path[96];
        const int n = snprintf(path, sizeof(path), "/v1.%u?user=oper&auth=%s", minor, token);
        const bool ok = n > 0 && size_t(n) < sizeof(path) && socket_.open(key_.host, path);
        if (ok) key_.opened = esp_timer_get_time();
        mbedtls_platform_zeroize(path, sizeof(path));
        return ok;
    }

    bool identify(char *body)
    {
        constexpr auto identity = "{\"req\":\"constantRead\",\"id\":1,\"params\":{\"path\":[\"dev.macAddr\",\"dev.prodFamily\"]}}";
        const int length = request(identity, body, 4096);
        return length > 0 && pixlite_identity_matches(body, length, 1, key_.mac);
    }

    int request(const char *message, char *body, int capacity, const Job *job = nullptr, bool *sent = nullptr)
    {
        uint32_t now = 0;
        if (!wired_interface(&now) || now != key_.local) return -1;
        client_.watch(job, sent);
        const int length = socket_.request(message, body, capacity);
        client_.watch(nullptr, nullptr);
        return length;
    }

private:
    pg_connection_key_t key_{};
    WiredController client_;
    PixLiteSocket<WiredController> socket_;
};

cJSON *load_catalogue(OperatorChannel &channel, char *body)
{
    constexpr auto request = "{\"req\":\"fileList\",\"id\":2,\"params\":{\"pattern\":[\"*.scn\",\"*.pl\"]}}";
    const int length = channel.request(request, body, kCatalogueLimit);
    cJSON *files = nullptr;
    if (length > 0) pixlite_decode_catalogue(body, length, 2, &files);
    return files;
}

constexpr auto kReadStatus = "{\"req\":\"statusRead\",\"id\":3}";

cJSON *load_visible_media(OperatorChannel &channel, char *body)
{
    cJSON *files = load_catalogue(channel, body);
    if (!files) return nullptr;
    cJSON *items = cJSON_CreateArray();
    cJSON *entry;
    cJSON_ArrayForEach(entry, files) {
        if (!items || !cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(entry, "visible"))) continue;
        const char *name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "name"));
        cJSON *item = name ? cJSON_CreateString(name) : nullptr;
        if (item && cJSON_AddItemToArray(items, item)) continue;
        cJSON_Delete(item);
        cJSON_Delete(items);
        items = nullptr;
    }
    cJSON_Delete(files);
    return items;
}

cJSON *load_output(OperatorChannel &channel, char *body)
{
    const int length = channel.request(kReadStatus, body, PIXLITE_STATUS_BYTES);
    pixlite_status_t status{};
    if (length <= 0 || !pixlite_decode_status(body, length, 3, &status)) return nullptr;
    pixlite_intensity_t intensity{};
    pixlite_decode_intensity(body, length, 3, &intensity);
    const auto &pixels = intensity.outputs[0];
    cJSON *output = cJSON_CreateObject();
    cJSON *items = cJSON_CreateArray();
    // Publish only the selected controller's output state. The USB response
    // uses the existing bounded Browse item and never carries credentials.
    if (output && items && cJSON_AddStringToObject(output, "mode", status.mode) &&
        (!status.operation || cJSON_AddStringToObject(output, "operation", status.operation)) &&
        (!status.file[0] || cJSON_AddStringToObject(output, "file", status.file)) &&
        (!status.playlist_item[0] || cJSON_AddStringToObject(output, "playlistItem", status.playlist_item)) &&
        (!status.has_pause || cJSON_AddBoolToObject(output, "paused", status.paused)) &&
        (!status.has_error || cJSON_AddNumberToObject(output, "error", status.error_code)) &&
        (!pixels.present || (cJSON_AddNumberToObject(output, "live", pixels.live_factor) &&
            cJSON_AddNumberToObject(output, "programmed", pixels.programmed_factor) &&
            cJSON_AddBoolToObject(output, "override", pixels.high_priority))) &&
        cJSON_AddItemToArray(items, output)) return items;
    cJSON_Delete(output);
    cJSON_Delete(items);
    return nullptr;
}

Result set_intensity(OperatorChannel &channel, const Job &job,
                     const pixlite_intensity_t &before, char *body)
{
    char command[PG_COMMAND_CAPACITY];
    const auto &action = job.adjustment;
    const bool release = action.intensity == Intensity::Release;
    // Pixel output is index 0. Aux outputs retain their own intensity and priority.
    if (!pixlite_intensity_fade_request(5, 0, release, action.percent, action.intensity_fade_ms,
                                       command, sizeof(command))) return Result::Refused;
    bool sent = false;
    int length = channel.request(command, body, PIXLITE_STATUS_BYTES, &job, &sent);
    if (!sent && !still_fresh(job)) return Result::Stale;
    const pixlite_ack_t ack = length > 0 ? pixlite_intensity_ack(body, length, 5) : PIXLITE_ACK_UNKNOWN;
    if (ack == PIXLITE_ACK_REJECTED) return Result::Refused;
    if (ack != PIXLITE_ACK_ACCEPTED) return sent ? Result::Unknown : Result::Unreachable;
    pixlite_intensity_t after{};
    length = channel.request(kReadStatus, body, PIXLITE_STATUS_BYTES);
    // A valid acknowledgment does not establish completion of a timed fade.
    return length > 0 && pixlite_decode_intensity(body, length, 3, &after) &&
        pixlite_intensity_matches(&before, &after, 0, release, action.percent) && !action.intensity_fade_ms
        ? Result::Confirmed : Result::Accepted;
}

using ActiveChannel = std::unique_ptr<OperatorChannel>;

// A probe lives only for this row of this job. Never cache Operator policy
// between cues. The socket still checks the peer certificate against its MAC.
struct ChannelProbe {
    uint32_t local = 0;
    uint8_t minor = 0;
};

Result probe_channel(const Profile &target, Job &job, char *body, ActiveChannel &active, ChannelProbe &probe)
{
    if (!site_time_ready || time(nullptr) < kFirstValidTime) return Result::WaitingForTime;
    if (!still_fresh(job)) return Result::Stale;
    if (!wired_interface(&probe.local)) return Result::Unreachable;
    if (active && active->matches(target, probe.local, job.configuration)) return Result::NotRun;
    active.reset();
    const int64_t start = esp_timer_get_time();
    const int length = read_version(target, body, 4096);
    job.timing.version_ms = CueTiming::between(start, esp_timer_get_time(), job.timing.version_ms);
    pixlite_version_t version{};
    if (length <= 0) return Result::Unreachable;
    if (!still_fresh(job)) return Result::Stale;
    if (!pixlite_decode_version(body, length, &version) ||
        (version.operator_info_available && (!version.operator_enabled || !version.operator_auth_required)))
        return Result::Refused;
    probe.minor = version.minor;
    return Result::NotRun;
}

Result open_channel(const Profile &target, Job &job, ActiveChannel &active, const ChannelProbe &probe)
{
    // A peer's probe can take seconds. Recheck the route, clock and job
    // before sending credentials. Dispatch checks socket age before use.
    if (!site_time_ready || time(nullptr) < kFirstValidTime) return Result::WaitingForTime;
    if (!still_fresh(job)) return Result::Stale;
    uint32_t local = 0;
    if (!wired_interface(&local) || local != probe.local) return Result::Unreachable;
    if (active) return Result::NotRun;
    active.reset(new (std::nothrow) OperatorChannel(target, local, job.configuration));
    if (!active) return Result::Busy;
    const int64_t start = esp_timer_get_time();
    const bool opened = active->open(probe.minor, target.operator_token);
    job.timing.socket_ms = CueTiming::between(start, esp_timer_get_time(), job.timing.socket_ms);
    return opened ? Result::NotRun : Result::Unreachable;
}

Result prepare_channel(const Profile &target, Job &job, char *body, ActiveChannel &active)
{
    ChannelProbe probe;
    const auto status = probe_channel(target, job, body, active, probe);
    return status == Result::NotRun ? open_channel(target, job, active, probe) : status;
}

Result dispatch(const Profile &target, Job &job, char *body, ActiveChannel &active, bool prepared = false)
{
    if (prepared) {
        // Concurrent actions may use their own verified channels only.
        // Do not reopen a socket in the middle of someone else's request.
        uint32_t local = 0;
        if (!site_time_ready || time(nullptr) < kFirstValidTime) return Result::WaitingForTime;
        if (!still_fresh(job)) return Result::Stale;
        if (!active || !wired_interface(&local) || !active->matches(target, local, job.configuration))
            return Result::Unreachable;
    } else {
        const Result ready = prepare_channel(target, job, body, active);
        if (ready != Result::NotRun) return ready;
    }
    int length;
    // A live TLS session does not replace the per-action identity or media
    // checks. A failed transaction is discarded, never replayed.
    OperatorChannel &channel = *active;
    Result outcome = Result::Refused;
    if (channel.identify(body)) {
        bool media_exists = job.cue.kind != PG_CUE_FILE;
        if (!media_exists && still_fresh(job)) {
            cJSON *files = load_catalogue(channel, body);
            if (files) {
                cJSON *entry;
                cJSON_ArrayForEach(entry, files) {
                    const char *name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "name"));
                    // Match the panel's catalogue admission for hidden media.
                    if (name && strcmp(name, job.cue.filename) == 0 &&
                        cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(entry, "visible"))) media_exists = true;
                }
            }
            cJSON_Delete(files);
        }
        char command[PG_COMMAND_CAPACITY];
        const bool adjust = job.adjustment.intensity != Intensity::Keep;
        pixlite_intensity_t before{};
        bool can_adjust = false;
        if (adjust && media_exists && still_fresh(job)) {
            length = channel.request(kReadStatus, body, PIXLITE_STATUS_BYTES);
            can_adjust = length > 0 && pixlite_decode_intensity(body, length, 3, &before) && before.outputs[0].present;
        }
        if (!still_fresh(job)) outcome = Result::Stale;
        else if (can_adjust && !job.cue.kind) outcome = set_intensity(channel, job, before, body);
        else if (media_exists && (!adjust || can_adjust) &&
                 pg_encode_cue_with_fade(&job.cue, 4, job.adjustment.playback_fade_ms, command, sizeof(command))) {
            bool sent = false;
            length = channel.request(command, body, PIXLITE_STATUS_BYTES, &job, &sent);
            const pixlite_ack_t ack = length > 0 ? pixlite_mode_ack(body, length, 4,
                pg_cue_request_name(job.cue.kind), nullptr) : PIXLITE_ACK_UNKNOWN;
            outcome = ack == PIXLITE_ACK_ACCEPTED ? Result::Accepted :
                      ack == PIXLITE_ACK_REJECTED ? Result::Refused : sent ? Result::Unknown : Result::Unreachable;
            if (!sent && !still_fresh(job)) outcome = Result::Stale;
            if (outcome == Result::Accepted || outcome == Result::Unknown) {
                pixlite_status_t status{};
                length = channel.request(kReadStatus, body, PIXLITE_STATUS_BYTES);
                if (length > 0 && pixlite_decode_status(body, length, 3, &status)) {
                    const bool live = status.mode && strcmp(status.mode, "live") == 0;
                    const bool blank = status.mode && status.operation && !status.has_error &&
                        strcmp(status.mode, "playback") == 0 && strcmp(status.operation, "Blank") == 0;
                    const bool matches = job.cue.kind == PG_CUE_LIVE ? live : job.cue.kind == PG_CUE_BLANK ? blank :
                        pixlite_status_matches_file(&status, job.cue.filename, job.cue.loop);
                    if (matches && outcome == Result::Accepted) outcome = Result::Confirmed;
                    // An accepted playlist can still refer to a deleted
                    // scene. Only attribute the error to this exact file.
                    if (outcome == Result::Accepted && job.cue.kind == PG_CUE_FILE &&
                        status.has_error && status.error_code == PIXLITE_FILE_NOT_FOUND &&
                        !strcmp(status.file, job.cue.filename)) outcome = Result::MissingMedia;
                }
            }
            // Do not apply the second action to the previous playback mode.
            if (adjust && outcome == Result::Accepted) outcome = Result::Partial;
            if (adjust && pg_can_adjust(true, outcome == Result::Confirmed ? PG_CONFIRMED : PG_UNCERTAIN)) {
                const Result adjusted = set_intensity(channel, job, before, body);
                if (adjusted == Result::Accepted) outcome = Result::Accepted;
                else if (adjusted != Result::Confirmed) outcome = Result::Partial;
            }
        }
    }
    return outcome;
}

void commission(char *body)
{
    Profile target{};
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    const auto request = browse.state;
    if (!browse_pending(request)) {
        xSemaphoreGive(profile_lock);
        return;
    }
    if (esp_timer_get_time() >= browse.expires) {
        mbedtls_platform_zeroize(&browse.target, sizeof(browse.target));
        browse.state = Browse::Failed;
        xSemaphoreGive(profile_lock);
        return;
    }
    browse.state = Browse::Running;
    target = browse.target;
    mbedtls_platform_zeroize(&browse.target, sizeof(browse.target));
    xSemaphoreGive(profile_lock);

    cJSON *items = nullptr;
    auto state = Browse::Failed;
    if (request == Browse::Scan) items = pg_sonoff_discover();
    else if (!site_time_ready || time(nullptr) < kFirstValidTime) state = Browse::Time;
    else if (body) {
        pixlite_version_t version{};
        int length = read_version(target, body, 4096);
        if (length > 0 && pixlite_decode_version(body, length, &version) &&
            (!version.operator_info_available || (version.operator_enabled && version.operator_auth_required))) {
            uint32_t local = 0;
            wired_interface(&local);
            OperatorChannel channel(target, local, 0);
            if (channel.open(version.minor, target.operator_token) && channel.identify(body)) {
                items = request == Browse::Output ? load_output(channel, body) :
                    load_visible_media(channel, body);
            }
        }
    }
    mbedtls_platform_zeroize(&target, sizeof(target));
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    browse.items = items;
    browse.state = items ? Browse::Ready : state;
    xSemaphoreGive(profile_lock);
}

struct Run {
    Profile &target;
    Job &job;
    const pg_plan_t &plan;
    const Peers &additional;
    char *body;
    unsigned current;
    ActiveChannel &active;
    Result prepared;
    Job &receipt;
    bool paired;
};

void publish_locked(const Job &job, Result status)
{
    if (!job.ticket || configuration != job.configuration) return;
    const auto *item = pg_resolve(&library.store, PG_WEB, job.saved_id, 0);
    if (item) {
        receipts[item - library.store.items].publish(job.ticket, job.outcomes, status, job.timing);
        ++activity;
    }
}

void record_step(Run &run, unsigned target, const pg_action_t &action, Result outcome)
{
    const auto &row = run.plan.rows[action.payload];
    const Result completed = pg_sonoff::row_result(row, action.step, outcome);
    if (completed == Result::NotRun) return;
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    // Only the per-target outcomes are shared between workers. Publish
    // with the same lock used by the HTTP reader and input admission.
    run.receipt.outcomes[target] = completed;
    if (run.plan.count != 1 || row.targets != (1u << target))
        publish_locked(run.receipt, Result::Queued);
    xSemaphoreGive(profile_lock);
}

bool replaced_before_start(const Job &job, unsigned target, const pg_output_t &row)
{
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    const bool replaced = pg_playback_replaced(&pending_playback, target, job.ticket, row.playback != 0);
    xSemaphoreGive(profile_lock);
    return replaced;
}

bool next_owns_probe(const Job &job, unsigned target)
{
    // Peek under the admission lock. The sole worker owns the queue head.
    // Never consume or run its command as part of this job.
    Job next{};
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    const bool use = xQueuePeek(queue, &next, 0) == pdTRUE && next.saved_id &&
        pg_next_owns_probe(&pending_playback, target, next.ticket, job.configuration,
                           next.configuration, next.received, esp_timer_get_time());
    xSemaphoreGive(profile_lock);
    return use;
}

pg_result_t run_step(void *context, uint32_t revision, unsigned target, const pg_action_t *action)
{
    Run &run = *static_cast<Run *>(context);
    if (target >= kControllers || revision != run.plan.revision || action->payload >= run.plan.count)
        return PG_BLOCKED;
    const auto &item = run.plan.rows[action->payload];
    // Claim slots in ascending order. Slot zero already has
    // the primary credentials. One offline controller must not exhaust the
    // next controller's deadline. Its two steps still share one budget.
    if (run.current != target) {
        // Decide once per controller, before starting its transaction. Finish
        // active writes and their readback. PG_BLOCKED also skips a dependent
        // level, but other targets and independent level rows still run.
        if (replaced_before_start(run.job, target, item)) {
            record_step(run, target, *action, Result::Superseded);
            return PG_BLOCKED;
        }
        run.current = target;
        if (target) select_peer(run.target, run.additional[target-1]);
        if (run.prepared != Result::NotRun) {
            record_step(run, target, *action, run.prepared);
            return PG_BLOCKED;
        }
    }
    if (!still_fresh(run.job)) {
        record_step(run, target, *action, Result::Stale);
        return PG_BLOCKED;
    }
    run.job.cue = {};
    run.job.adjustment = {};
    if (action->step == PG_PLAYBACK) {
        run.job.cue.kind = static_cast<pg_cue_kind_t>(item.playback);
        run.job.cue.loop = item.loop;
        memcpy(run.job.cue.filename, item.file, sizeof(item.file));
        run.job.adjustment.playback_fade_ms = item.fade_ms;
    } else {
        run.job.adjustment.intensity = item.level == PG_SET ? Intensity::Set : Intensity::Release;
        run.job.adjustment.percent = item.percent;
        run.job.adjustment.intensity_fade_ms = item.level_ms;
    }
    const Result outcome = dispatch(run.target, run.job, run.body, run.active, run.paired);
    record_step(run, target, *action, outcome);
    if (outcome != Result::Confirmed) run.active.reset();
    if (outcome == Result::Confirmed) return PG_CONFIRMED;
    if (outcome == Result::Accepted) return PG_ACCEPTED;
    return outcome == Result::Unknown ? PG_UNCERTAIN : PG_REJECTED;
}

// Both sockets must finish preflight before either worker can issue
// commands. A worker owns its socket and response buffer until joined.
struct Partner {
    Run &run;
    const pg_schedule_t &schedule;
    unsigned slot;
    SemaphoreHandle_t done;
};

void run_partner(void *context)
{
    auto &partner = *static_cast<Partner *>(context);
    pg_report_t report{};
    pg_dispatch_target(&partner.run.plan, &partner.schedule, partner.slot, run_step, &partner.run, &report);
    peer_stack_free = uxTaskGetStackHighWaterMark(nullptr);
    xSemaphoreGive(partner.done);
    vTaskDelete(nullptr);
}

// Concurrent software TLS handshakes reset the classic ESP32 on the
// bench. Open sockets sequentially. Only overlap the authenticated
// transactions, and only if enough internal memory remains for both.
Result execute(Profile &target, Job &job, const pg_plan_t &plan, const Peers &additional,
               char *body, ActiveChannel &active)
{
    parallel_pairs = 0;
    last_channels = 1;
    if (!job.saved_id) return dispatch(target, job, body, active);
    if (plan.id != job.saved_id) return Result::Stale;
    pg_schedule_t schedule{};
    if (!pg_schedule_plan(&plan, plan.revision, &schedule)) return Result::Refused;
    pg_report_t report{};
    uint16_t remaining = schedule.targets;
    while (remaining) {
        const unsigned first = __builtin_ctz(remaining);
        remaining &= ~(1u << first);
        ActiveChannel other;
        Result prepared = Result::NotRun, next = Result::NotRun;
        int64_t second_deadline = 0;
        job.deadline = esp_timer_get_time() + kDispatchDeadlineUs;
        std::unique_ptr<Profile> other_target;
        if (remaining && heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) > 80000)
            other_target.reset(new (std::nothrow) Profile{});
        const bool pair = bool(other_target);
        const unsigned second = pair ? __builtin_ctz(remaining) : 0;
        if (pair) {
            last_channels = 2;
            remaining &= ~(1u << second);
            if (first) select_peer(target, additional[first-1]);
            select_peer(*other_target, additional[second-1]);
            ChannelProbe probes[2]{};
            pg_sonoff::ChannelSetup setup[2] = {{job.deadline, Result::NotRun}, {job.deadline, Result::NotRun}};
            pg_sonoff::prepare_pair(setup, esp_timer_get_time,
                [&](unsigned i, pg_sonoff::SetupPhase phase, int64_t deadline) {
                    const unsigned slot = i ? second : first;
                    auto &channel = i ? other : active;
                    auto &selected = i ? *other_target : target;
                    const bool replaced = replaced_before_start(job, slot, plan.rows[schedule.row[slot]]);
                    // Only the first socket survives a pair, and only when both
                    // rows were superseded. Finish its successful version check
                    // for the next owner without authorising the old action.
                    if (replaced && (i || phase != pg_sonoff::SetupPhase::Socket || channel ||
                                     setup[1].result != Result::Superseded || !next_owns_probe(job, slot)))
                        return Result::Superseded;
                    job.deadline = deadline;
                    const Result state = phase == pg_sonoff::SetupPhase::Version
                        ? probe_channel(selected, job, body, channel, probes[i])
                        : open_channel(selected, job, channel, probes[i]);
                    if (state != Result::NotRun) channel.reset();
                    return replaced ? Result::Superseded : state;
                });
            prepared = setup[0].result;
            next = setup[1].result;
            job.deadline = setup[0].deadline;
            second_deadline = setup[1].deadline;
        }
        Run run{target,job,plan,additional,body,kControllers,active,prepared,job,pair};
        if (!pair) {
            pg_dispatch_target(&plan, &schedule, first, run_step, &run, &report);
            continue;
        }
        Job sibling = job;
        sibling.deadline = second_deadline;
        Run peer{*other_target,sibling,plan,additional,body,kControllers,other,next,job,true};
        Partner partner{peer, schedule, second, nullptr};
        bool started = false;
        std::unique_ptr<char[]> buffer;
        // The second handshake may outlast the first socket's reuse
        // window. Recheck both before allowing concurrent transactions.
        // Otherwise the serial path can open a fresh verified connection
        // before the first write, without racing another TLS handshake.
        uint32_t local = 0;
        if (prepared == Result::NotRun && active && other && wired_interface(&local) &&
            active->matches(target, local, job.configuration) &&
            other->matches(*other_target, local, job.configuration) &&
            heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) > 60000) {
            buffer.reset(new (std::nothrow) char[kCatalogueLimit + 1]);
            if (buffer) partner.done = xSemaphoreCreateBinary();
            if (partner.done) {
                peer.body = buffer.get();
                started = xTaskCreatePinnedToCore(run_partner, "pg-peer", 12288, &partner, 1, nullptr, 1) == pdPASS;
            }
        }
        if (!started) {
            buffer.reset();
            run.paired = peer.paired = false;
            peer.body = body;
        }
        const auto first_start = esp_timer_get_time();
        pg_dispatch_target(&plan, &schedule, first, run_step, &run, &report);
        if (started) {
            xSemaphoreTake(partner.done, portMAX_DELAY);
            ++parallel_pairs;
        } else {
            sibling.deadline = pg_sonoff::after_peer(sibling.deadline, first_start, esp_timer_get_time());
            pg_dispatch_target(&plan, &schedule, second, run_step, &peer, &report);
        }
        if (partner.done) vSemaphoreDelete(partner.done);
        // If neither row started, let the immediately queued replacement
        // reuse the verified socket. The usual five-second expiry, address,
        // configuration and identity checks still apply. Never retry a write.
        if (job.outcomes[first] != Result::Superseded || job.outcomes[second] != Result::Superseded)
            active.reset();
        other.reset();
        mbedtls_platform_zeroize(other_target.get(), sizeof(Profile));
    }
    return pg_sonoff::summary(job.outcomes);
}

void finish_job(const Job &job, Result outcome)
{
    worker_stack_free = uxTaskGetStackHighWaterMark(nullptr);
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    if (configuration == job.configuration) {
        // A later button press may already be in the queue. Its pending
        // status must not look confirmed by the preceding transaction.
        if (job.ticket ? job.ticket == next_ticket : result.load() != Result::Queued)
            result = outcome;
        publish_locked(job, outcome);
    }
    xSemaphoreGive(profile_lock);
}

void worker(void *)
{
    // One worker is the sole command sender. Cap the catalogue allocation and
    // leave the Zigbee radio loop free to receive and acknowledge packets.
    static_assert(kCatalogueLimit >= PIXLITE_STATUS_BYTES);
    ActiveChannel active;
    char *body = static_cast<char *>(malloc(kCatalogueLimit + 1));
    for (;;) {
        Job job{};
        // Reuse only while draining a burst. Release the controller socket
        // immediately on an empty queue, before waiting or serving setup.
        if (xQueueReceive(queue, &job, active ? 0 : pdMS_TO_TICKS(100)) != pdTRUE) {
            if (active) { active.reset(); continue; }
            commission(body);
            continue;
        }
        if (!body) { finish_job(job, Result::Busy); continue; }
        const int64_t now = esp_timer_get_time();
        if (!pg_queue_fresh(job.saved_id != 0, job.received, now)) { finish_job(job, Result::Stale); continue; }
        // Bound the wait before dispatch separately from the lifetime of an
        // active transaction, which can require several verified handshakes.
        job.timing.wait_ms = CueTiming::between(job.received, now);
        job.deadline = now + kDispatchDeadlineUs;
        Profile snapshot{};
        xSemaphoreTake(profile_lock, portMAX_DELAY);
        snapshot = profile;
        // The queue owner alone reuses this immutable snapshot.
        static pg_plan_t plan;
        plan.id = 0;
        static Peers additional{};
        if (job.configuration == configuration && job.saved_id &&
            capture(library, job.saved_id, plan))
            memcpy(additional, peers, sizeof(peers));
        xSemaphoreGive(profile_lock);
        const Result outcome = execute(snapshot, job, plan, additional, body, active);
        job.timing.total_ms = CueTiming::between(job.received, esp_timer_get_time());
        if (outcome != Result::Confirmed && outcome != Result::Superseded) active.reset();
        mbedtls_platform_zeroize(additional, sizeof(additional));
        finish_job(job, outcome);
        mbedtls_platform_zeroize(&snapshot, sizeof(snapshot));
    }
}

void enqueue_locked(unsigned index)
{
    if (!queue || !assigned(profile, index)) return;
    const Job job{cue_at(profile, index), profile.adjustments[index], configuration, esp_timer_get_time(), 0};
    if (xQueueSend(queue, &job, 0) != pdTRUE) result = Result::Busy;
}

void flush_taps_locked(int64_t now)
{
    for (unsigned i = 0; i < 2; ++i) {
        if (!pending_taps[i] || now < pending_taps[i]) continue;
        pending_taps[i] = 0;
        enqueue_locked(i);
    }
}

bool queue_saved_locked(const pg_saved_cue_t *item, pg_source_t source, int64_t received)
{
    if (!queue || !item || storage_fault || pg_decide(source, false, item->confirm, false) != PG_RUN) return false;
    if (!++next_ticket) ++next_ticket;
    const Job job{{}, {}, configuration, received, 0, item->id, next_ticket};
    const bool accepted = xQueueSend(queue, &job, 0) == pdTRUE;
    if (accepted) {
        pg_claim_playback(&pending_playback, next_ticket, item, &library.tail.extra);
        const uint16_t mask = library.pages[item-library.store.items].playback;
        for (unsigned slot=0; slot<kControllers; ++slot)
            if (mask & (1u << slot)) pending_playback.ticket[slot] = next_ticket;
    }
    const Result status = accepted ? Result::Queued : Result::Busy;
    auto &seen = receipts[item - library.store.items];
    seen.admit(next_ticket, source, accepted);
    ++activity;
    result = status;
    return accepted;
}

// At these two entry points the packet has already left the UDP socket or
// the Zigbee parser. Allow a brief handoff from a concurrent overview read.
// Both callbacks run in the Tasmota task. Never block it on a long edit.
bool acquire_input_lock()
{
    return profile_lock && xSemaphoreTake(profile_lock, 1) == pdTRUE;
}

void enqueue_osc(unsigned index, unsigned generation, bool numeric, int64_t now)
{
    static pg_osc_pacing_t gate{};
    if (!acquire_input_lock()) return;
    if (generation == configuration) {
        // Resolve first. A numeric alias of a USB action must observe the
        // same repeat guard as its name. A busy queue consumes the attempt
        // without taking playback ownership from an already accepted job.
        const auto *item = numeric ? pg_resolve(&library.store, PG_OSC, index + 1, 0) : nullptr;
        if (item) {
            if (pg_osc_admit(&gate, item->osc, now)) queue_saved_locked(item, PG_OSC, now);
        } else if (index < kLegacyGestures && assigned(profile, index) && pg_osc_admit(&gate, 0, now)) {
            enqueue_locked(index);
        }
    }
    xSemaphoreGive(profile_lock);
}

bool recent_event(const LearnedFrame &earlier, const LearnedFrame &frame, int64_t window)
{
    return earlier.sender == frame.sender && earlier.event == frame.event &&
        earlier.transaction == frame.transaction && frame.at - earlier.at < window;
}

void route_learned_locked(const LearnedFrame &frame)
{
    const bool learning = pg_sonoff_learning_sender(&zigbee_input, frame.sender, frame.at);
    if (!frame.event || recent_event(captured_event, frame, PG_SONOFF_LEARN_US)) return;
    for (unsigned i = 0; i < profile.input_count; ++i) {
        const auto &input = profile.inputs[i];
        if (profile.devices[input.device].ieee != frame.sender || input.event != frame.event) continue;
        if (recent_event(last_events[i], frame, PG_SONOFF_DUPLICATE_US)) return;
        if (!last_events[i].at) ++activity; // First sighting, even if unassigned.
        last_events[i] = frame;
        const auto *mapped = pg_resolve(&library.store, PG_ZIGBEE, frame.event, frame.sender);
        if (!learning && mapped) queue_saved_locked(mapped, PG_ZIGBEE, frame.at);
        else if (!learning && queue && (input.cue.kind || input.adjustment.intensity != Intensity::Keep)) {
            const Job job{input.cue, input.adjustment, configuration, frame.at, 0};
            if (xQueueSend(queue, &job, 0) != pdTRUE) result = Result::Busy;
        }
        break;
    }
    if (learning && learn_events && zigbee_input.learned_cue < 0) {
        captured_event = frame;
        zigbee_input.learned_cue = 0; // Capture one event and leave mapped actions disarmed during Learn.
    }
}
} // namespace

// Emit one item at a time. Never allocate a cJSON tree for all 32 actions.
// The revision check prevents mixing two profiles in a streamed response.
bool pg_gateway_state(pg_chunk_fn emit, void *context, const char *watch)
{
    char name[32];
    pg_sonoff_copy_name(name);
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    const unsigned generation = configuration;
    const bool clock_ready = site_time_ready.load();
    const auto status = result.load();
    const pg_sonoff::OverviewToken token(session_id, generation, library.store.revision, activity,
                                         status, clock_ready, storage_fault);
    // Most watch requests finish here without touching the media catalogue,
    // allocating a cJSON tree or serialising the cue library.
    if (token.matches(watch)) {
        xSemaphoreGive(profile_lock);
        return emit(context, "{\"same\":true}");
    }
    cJSON *state = cJSON_CreateObject();
    if (!state) {
        xSemaphoreGive(profile_lock);
        return false;
    }
    const unsigned count = library.store.count;
    unsigned extra_used = 0;
    for (unsigned i=0; i<count; ++i) {
        const auto &cue = library.store.items[i];
        uint16_t mask = cue.targets | library.pages[i].targets;
        for (unsigned j=0; j<library.tail.extra.count; ++j)
            if (library.tail.extra.rows[j].id == cue.id) mask |= library.tail.extra.rows[j].targets;
        extra_used += __builtin_popcount(mask) - 1;
    }
    // The USB browser can inspect other controllers. Only publish a list
    // requested here against the current saved controller and revision.
    const bool visible = !watch && browse.from_web && browse.generation == generation;
    const bool media_ready = visible && browse.state == Browse::Ready;
    const char *media = !visible ? "idle" : media_ready ? "ready" :
        browse_pending(browse.state) || browse.state == Browse::Running ? "pending" : "failed";
    char *files = media_ready ? cJSON_PrintUnformatted(browse.items) : nullptr;
    const bool valid = (!media_ready || files) && describe_profile_locked(state, true) && describe_peers(state) &&
        cJSON_AddStringToObject(state, "primaryName", primary_label()) &&
        cJSON_AddNumberToObject(state, "controllerLimit", kControllers) &&
        cJSON_AddNumberToObject(state, "extraFree", PG_CUE_LIMIT * (PG_CUE_TARGETS - 1) - extra_used) &&
        cJSON_AddStringToObject(state, "mediaMac", visible ? target_mac(browse.web_slot) : "") &&
        cJSON_AddNumberToObject(state, "heapFree", heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)) &&
        cJSON_AddNumberToObject(state, "heapLargest", heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)) &&
        cJSON_AddNumberToObject(state, "webStackFree", uxTaskGetStackHighWaterMark(nullptr)) &&
        cJSON_AddNumberToObject(state, "workerStackFree", worker_stack_free.load()) &&
        cJSON_AddNumberToObject(state, "lastChannels", last_channels.load()) &&
        cJSON_AddNumberToObject(state, "parallelPairs", parallel_pairs.load()) &&
        cJSON_AddNumberToObject(state, "peerStackFree", peer_stack_free.load()) &&
        cJSON_AddStringToObject(state, "media", media) &&
        cJSON_AddStringToObject(state, "name", name) &&
        cJSON_AddStringToObject(state, "build", PIXLITE_GATEWAY_VERSION PIXLITE_GATEWAY_RELEASE_SUFFIX) &&
        cJSON_AddStringToObject(state, "watch", token.text) &&
        add_uint32(state, "latest", next_ticket) &&
        cJSON_AddBoolToObject(state, "clock", clock_ready) &&
        cJSON_AddBoolToObject(state, "fault", storage_fault) &&
        cJSON_AddStringToObject(state, "result", describe_result(status)) &&
        add_uint32(state, "session", session_id) &&
        add_uint32(state, "generation", generation) &&
        add_uint32(state, "revision", library.store.revision);
    xSemaphoreGive(profile_lock);
    char *json = valid ? cJSON_PrintUnformatted(state) : nullptr;
    cJSON_Delete(state);
    if (!json) { cJSON_free(files); return false; }
    json[strlen(json)-1] = 0;
    bool ok = emit(context, json) && emit(context, ",\"files\":") &&
        emit(context, files ? files : "[]") && emit(context, ",\"cues\":[");
    cJSON_free(files);
    cJSON_free(json);
    for (unsigned i = 0; i < count && ok; ++i) {
        cJSON *entry = cJSON_CreateObject();
        if (!entry) return false;
        xSemaphoreTake(profile_lock, portMAX_DELAY);
        ok = generation == configuration && describe_item(library.store.items[i], entry);
        const CueTiming timing = receipts[i].timing;
        xSemaphoreGive(profile_lock);
        // Snapshot with the ticket, but allocate diagnostics outside the
        // input lock. Watch polls use the same receipt as ordinary reads.
        if (ok && timing.available()) {
            cJSON *ms = cJSON_AddObjectToObject(entry, "timingMs");
            ok = ms && cJSON_AddNumberToObject(ms, "wait", timing.wait_ms) &&
                 cJSON_AddNumberToObject(ms, "version", timing.version_ms) &&
                 cJSON_AddNumberToObject(ms, "socket", timing.socket_ms) &&
                 cJSON_AddNumberToObject(ms, "total", timing.total_ms);
        }
        json = ok ? cJSON_PrintUnformatted(entry) : nullptr;
        cJSON_Delete(entry);
        ok = json && (!i || emit(context, ",")) && emit(context, json);
        cJSON_free(json);
    }
    return ok && emit(context, "]}");
}

int pg_gateway_change(cJSON *request)
{
    const char *op = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(request, "op"));
    unsigned id;
    if (!op || !read_integer(cJSON_GetObjectItemCaseSensitive(request, "id"), UINT32_MAX, id)) return 400;
    const bool run = !strcmp(op, "run"), remove = !strcmp(op, "remove");
    const bool media = !strcmp(op, "media");
    const bool rename = !strcmp(op, "rename");
    if ((!run && !remove && !media && !rename && strcmp(op, "save")) || (rename && id)) return 400;
    auto matches = [request](const char *key, uint32_t value) {
        const cJSON *field = cJSON_GetObjectItemCaseSensitive(request, key);
        return cJSON_IsNumber(field) && field->valuedouble == value;
    };
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    if (storage_fault || editing || profile.schema != kProfile || !matches("session", session_id) ||
        !matches("generation", configuration) || !matches("revision", library.store.revision)) {
        xSemaphoreGive(profile_lock);
        return 409;
    }
    if (rename) {
        const int status = rename_locked(request);
        xSemaphoreGive(profile_lock);
        return status;
    }
    if (media) {
        const auto *mac = cJSON_GetObjectItemCaseSensitive(request, "mac");
        const int slot = mac ? slot_for(cJSON_GetStringValue(mac)) : 0;
        if (slot < 0) { xSemaphoreGive(profile_lock); return 400; }
        const bool available = site_time_ready && !browse_pending(browse.state) && browse.state != Browse::Running;
        if (available) {
            cJSON_Delete(browse.items);
            browse.items = nullptr;
            browse.from_web = true;
            browse.generation = configuration;
            browse.web_slot = slot;
            browse.target = profile;
            if (slot) select_peer(browse.target, peers[slot-1]);
            browse.expires = esp_timer_get_time() + 10000000;
            browse.state = Browse::Media;
        }
        xSemaphoreGive(profile_lock);
        return available ? 202 : 503;
    }
    if (run) {
        const auto *item = pg_resolve(&library.store, PG_WEB, id, 0);
        const int status = !item ? 400 : queue_saved_locked(item, PG_WEB, esp_timer_get_time()) ? 202 : 503;
        xSemaphoreGive(profile_lock);
        return status;
    }
    Library *draft = new (std::nothrow) Library{};
    editing = draft && prepare_library(request, *draft, id, remove);
    const bool reserved = editing;
    xSemaphoreGive(profile_lock);
    if (!reserved) {
        const int status = draft ? 400 : 503;
        delete draft;
        return status;
    }
    Library *check = new (std::nothrow) Library{};
    bool full = false;
    const bool saved = check && persist_library(kStore, library, *draft, *check, full);
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    if (saved) {
        library = *check;
        library.store.roster = roster();
        memset(receipts, 0, sizeof(receipts));
        ++configuration;
        xQueueReset(queue);
        result = Result::Saved;
    } else if (check && !full) {
        // A failed readback can mean a durable but unconfirmed change.
        // Do not accept more writes against this snapshot until reboot.
        storage_fault = true;
    }
    editing = false;
    xSemaphoreGive(profile_lock);
    delete check;
    delete draft;
    return saved ? 200 : full ? 507 : 503;
}

void pg_sonoff_site_time_synced()
{
    site_time_ready = time(nullptr) >= kFirstValidTime;
}

void pg_sonoff_init()
{
    pg_sonoff_adar_init();
    session_id = esp_random();
    library.store.version = library.store.revision = library.store.roster = 1;
    trust_anchor.dn.data = root_subject;
    trust_anchor.flags = BR_X509_TA_CA;
    br_x509_decoder_init(&root_decoder, append_root_subject, nullptr, nullptr, nullptr);
    br_x509_decoder_push(&root_decoder, pg_advatek_ca, sizeof(pg_advatek_ca));
    const auto *key = br_x509_decoder_get_pkey(&root_decoder);
    if (key && br_x509_decoder_isCA(&root_decoder) && trust_anchor.dn.len && !root_subject_overflow) {
        trust_anchor.pkey = *key;
        trust_ready = true;
    }
    profile_lock = xSemaphoreCreateMutex();
    queue = xQueueCreate(4, sizeof(Job));
    if (!queue || !profile_lock) return;
    nvs_handle_t nvs;
    const esp_err_t opened = nvs_open(kStore, NVS_READONLY, &nvs);
    if (opened != ESP_OK && opened != ESP_ERR_NVS_NOT_FOUND) storage_fault = true;
    if (opened == ESP_OK) {
        size_t size = 0;
        if (nvs_get_blob(nvs, "profile", nullptr, &size) == ESP_OK) {
            if (size == sizeof(LegacyProfile) &&
                nvs_get_blob(nvs, "profile", static_cast<LegacyProfile *>(&profile), &size) == ESP_OK &&
                profile.schema == kLegacyProfile) profile.schema = kProfile;
            else if (size == sizeof(ActionProfile) &&
                nvs_get_blob(nvs, "profile", static_cast<ActionProfile *>(&profile), &size) == ESP_OK &&
                profile.schema == kProfile) {}
            else if (size == sizeof(profile) && nvs_get_blob(nvs, "profile", &profile, &size) == ESP_OK &&
                profile.schema == kLearnedProfile && profile.device_count <= kMaxDevices &&
                profile.input_count <= kMaxInputs) profile.schema = kProfile;
            else profile = {};
        }
        if (profile.schema == kProfile)
            primary_name = pg_sonoff::load_primary_name(nvs, profile.target_mac);
        size = sizeof(peers);
        const auto loaded_peers = nvs_get_blob(nvs, "peers", peers, &size);
        if (loaded_peers != ESP_ERR_NVS_NOT_FOUND &&
            (loaded_peers != ESP_OK || (size != sizeof(peers) && size != 3*sizeof(Peer)) || !valid_peers(peers))) {
            mbedtls_platform_zeroize(peers, sizeof(peers));
            storage_fault = true;
        }
        size = 0;
        const esp_err_t loaded = nvs_get_blob(nvs, "cues", nullptr, &size);
        bool ok = loaded == ESP_ERR_NVS_NOT_FOUND;
        if (loaded == ESP_OK && size == sizeof(BankSelector)) {
            BankSelector root{};
            ok = nvs_get_blob(nvs, "cues", &root, &size) == ESP_OK && load_bank(root,library);
        } else if (loaded == ESP_OK && size <= sizeof(library)) {
            ok = nvs_get_blob(nvs, "cues", &library, &size) == ESP_OK && unpack(library,size);
        }
        if (!ok || !pg_valid_store(&library.store) || !compatible(profile, library)) {
            // Never publish a partial or retargeted flash record.
            library = {};
            storage_fault = true;
        }
        nvs_close(nvs);
    }
    library.store.roster = roster();
    if (profile.schema == kProfile) result = Result::Saved;
    if (xTaskCreatePinnedToCore(worker, "pixlite-http", kWorkerStackBytes, nullptr, 1, nullptr, 1) != pdPASS) {
        vQueueDelete(queue);
        queue = nullptr;
        result = Result::Busy;
    } else pg_lan_init();
}

bool pg_sonoff_configure(const char *text, size_t length)
{
    if (!profile_lock || !text || !length || length > kMaxConfig) return false;
    char terminated[kMaxConfig + 1];
    memcpy(terminated, text, length);
    terminated[length] = 0;
    const char *end = nullptr;
    cJSON *json = cJSON_ParseWithLengthOpts(terminated, length + 1, &end, true);
    Profile updated{};
    const cJSON *version = cJSON_GetObjectItemCaseSensitive(json, "actionVersion");
    const bool advanced = cJSON_IsNumber(version) && version->valuedouble == kProfile;
    const cJSON *learning = cJSON_GetObjectItemCaseSensitive(json, "learnVersion");
    const bool learned = cJSON_IsNumber(learning) && learning->valuedouble == 1;
    const bool valid = (!version || advanced) && json && end == terminated + length &&
        (!learning || learned) && decode_profile(json, &updated) &&
        (learned || !updated.device_count) && (advanced || !has_advanced_actions(updated));
    cJSON *credential = cJSON_GetObjectItemCaseSensitive(json, "token");
    if (cJSON_IsString(credential)) mbedtls_platform_zeroize(credential->valuestring, strlen(credential->valuestring));
    cJSON_Delete(json);
    mbedtls_platform_zeroize(terminated, sizeof(terminated));
    if (!valid) { mbedtls_platform_zeroize(&updated, sizeof(updated)); return false; }
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    // Earlier setup pages omit advanced actions. Keep an advanced profile intact.
    const bool saved = (learned || !profile.device_count) && (advanced || !has_advanced_actions(profile)) &&
        use_saved_token_locked(updated) && store_profile_locked(updated);
    xSemaphoreGive(profile_lock);
    mbedtls_platform_zeroize(&updated, sizeof(updated));
    return saved;
}

void pg_sonoff_peers_read(char *output, size_t capacity)
{
    snprintf(output, capacity, "unavailable");
    if (!profile_lock) return;
    cJSON *state = cJSON_CreateObject();
    if (!state) return;
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    const bool valid = describe_peers(state);
    xSemaphoreGive(profile_lock);
    if (!valid || !cJSON_PrintPreallocated(state, output, capacity, false))
        snprintf(output, capacity, "unavailable");
    cJSON_Delete(state);
}

bool pg_sonoff_peer(const char *text)
{
    if (!profile_lock || !text || strlen(text) > 384 || strchr(text, '[') ||
        *text != '{' || strchr(text+1, '{')) return false;
    cJSON *request = cJSON_ParseWithOpts(text, nullptr, true);
    static Peers draft{}, check{};
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    const bool valid = request && update_peer_locked(request, draft);
    if (valid) editing = true;
    xSemaphoreGive(profile_lock);
    cJSON *credential = cJSON_GetObjectItemCaseSensitive(request, "token");
    if (cJSON_IsString(credential)) mbedtls_platform_zeroize(credential->valuestring, strlen(credential->valuestring));
    cJSON_Delete(request);
    bool full = false;
    const bool saved = valid && persist_peers(draft, check, full);
    if (valid) {
        xSemaphoreTake(profile_lock, portMAX_DELAY);
        if (saved) {
            memcpy(peers, check, sizeof(peers));
            library.store.roster = roster();
            memset(receipts, 0, sizeof(receipts));
            ++configuration;
            xQueueReset(queue);
            result = Result::Saved;
        } else storage_fault = true;
        editing = false;
        xSemaphoreGive(profile_lock);
    }
    mbedtls_platform_zeroize(draft, sizeof(draft));
    mbedtls_platform_zeroize(check, sizeof(check));
    return saved;
}

void pg_sonoff_profile_read(char *output, size_t capacity)
{
    snprintf(output, capacity, "unavailable");
    if (!profile_lock) return;
    cJSON *state = cJSON_CreateObject();
    if (!state) return;
    // Serialize an explicit list of fields. Never send the stored token back
    // over serial, where the output can also be mirrored in device logs.
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    const bool described = describe_profile_locked(state) &&
        cJSON_AddNumberToObject(state, "webCues", library.store.count);
    xSemaphoreGive(profile_lock);
    uint32_t ip;
    char address[INET_ADDRSTRLEN];
    if (wired_interface(&ip) && inet_ntop(AF_INET, &ip, address, sizeof(address)))
        cJSON_AddStringToObject(state, "webAddress", address);
    if (described && cJSON_AddNumberToObject(state, "actionVersion", kProfile) &&
        cJSON_AddNumberToObject(state, "learnVersion", 1) &&
        cJSON_AddNumberToObject(state, "outputVersion", 1) &&
        cJSON_AddNumberToObject(state, "zigbeeModeVersion", 1) &&
        cJSON_AddNumberToObject(state, "oscVersion", 1) &&
        cJSON_AddStringToObject(state, "gatewayName", pg_sonoff_name()) &&
        cJSON_AddNumberToObject(state, "peerLimit", kControllers - 1) &&
        cJSON_AddBoolToObject(state, "webEnabled", pg_lan_enabled()) &&
        cJSON_AddBoolToObject(state, "siteTimeReady", site_time_ready) &&
        cJSON_PrintPreallocated(state, output, capacity, false)) {
        cJSON_Delete(state);
        return;
    }
    snprintf(output, capacity, "unavailable");
    cJSON_Delete(state);
}

bool pg_sonoff_profile_clear()
{
    if (!profile_lock) return false;
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    Profile empty{};
    const bool cleared = store_profile_locked(empty);
    xSemaphoreGive(profile_lock);
    return cleared;
}

void pg_sonoff_zigbee(uint64_t ieee, const char *model, uint16_t cluster, uint16_t group,
                      uint8_t endpoint, uint8_t command, uint8_t transaction,
                      unsigned payload_length, uint8_t payload_first)
{
    if (group || !acquire_input_lock()) return;
    // A received frame either records a gesture in RAM or queues a cue for this profile.
    const pg_sonoff_frame_t frame{ieee, esp_timer_get_time(), command, transaction};
    flush_taps_locked(frame.time_us);
    const uint32_t event = pg_zigbee_event(endpoint, cluster, command, payload_length, payload_first);
    route_learned_locked({ieee, event, transaction, frame.time_us});
    if ((learn_events && pg_sonoff_learning_sender(&zigbee_input, ieee, frame.time_us)) ||
        (event && recent_event(captured_event, {ieee, event, transaction, frame.time_us}, PG_SONOFF_LEARN_US))) {
        xSemaphoreGive(profile_lock);
        return;
    }
    const int index = payload_length ? -1 : pg_sonoff_cue_index(model, cluster, group, endpoint, command);
    int cue = pg_sonoff_route_frame(&zigbee_input, profile.button, frame, index);
    if (cue >= 0 && cue < 2 && strcmp(model, "TRADFRI on/off switch") == 0) {
        // A different rocker ends the previous gesture. Preserve press order.
        const int other = 1 - cue;
        if (pending_taps[other]) {
            pending_taps[other] = 0;
            enqueue_locked(other);
        }
        cue = pg_sonoff_rocker_tap(&pending_taps[cue], cue, frame.time_us, assigned(profile, cue + 3));
    }
    if (cue >= 0) enqueue_locked(static_cast<unsigned>(cue));
    xSemaphoreGive(profile_lock);
}

bool pg_sonoff_learn_start(const char *ieee, size_t length)
{
    if (!profile_lock || !ieee || (length != 16 && (length != 22 || memcmp(ieee + 16, " event", 6)))) return false;
    char address[17]{};
    for (size_t i = 0; i < 16; ++i) {
        if (!ascii_hex(ieee[i])) return false;
        address[i] = ieee[i];
    }
    const uint64_t sender = strtoull(address, nullptr, 16);
    if (!sender) return false;
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    // Pending rocker taps belong to the configured legacy button.
    if (sender == profile.button) pending_taps[0] = pending_taps[1] = 0;
    learn_events = length == 22;
    pg_sonoff_arm_learning(&zigbee_input, sender, esp_timer_get_time());
    xSemaphoreGive(profile_lock);
    return true;
}

const char *pg_sonoff_learn_status()
{
    if (!profile_lock) return "idle";
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    const char *state = pg_sonoff_learning_status(&zigbee_input, esp_timer_get_time());
    static char event[24];
    if (learn_events && zigbee_input.learn_sender && zigbee_input.learned_cue >= 0) {
        snprintf(event, sizeof(event), "event:%" PRIu32, captured_event.event);
        state = event;
    }
    xSemaphoreGive(profile_lock);
    return state;
}

void pg_sonoff_learn_cancel()
{
    if (!profile_lock) return;
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    zigbee_input.learn_sender = 0;
    xSemaphoreGive(profile_lock);
}

void pg_sonoff_network_poll()
{
    pg_sonoff_adar_poll();
    pg_lan_poll();
    static pg_osc_udp_t listener = PG_OSC_UDP_INITIALIZER;
    uint32_t allowed = 0, current_ip = 0;
    uint16_t port = 0;
    if (!profile_lock || xSemaphoreTake(profile_lock, 0) != pdTRUE) return;
    flush_taps_locked(esp_timer_get_time());
    // A continuous cue stream can keep the worker busy. Expire any queued USB
    // read and its transient credential even when it never reaches the worker.
    if (browse_pending(browse.state) && esp_timer_get_time() >= browse.expires) {
        mbedtls_platform_zeroize(&browse.target, sizeof(browse.target));
        browse.state = Browse::Failed;
    }
    allowed = profile.osc_sender;
    port = profile.osc_port;
    const unsigned generation = configuration;
    xSemaphoreGive(profile_lock);
    if (!port || !allowed || !wired_interface(&current_ip)) current_ip = 0;
    if (!pg_osc_udp_sync(&listener, current_ip, port, generation)) return;
    uint8_t packet[PG_OSC_MAX_PACKET + 1];
    const int count = pg_osc_udp_read(&listener, allowed, packet);
    if (count <= 0) return;
    char alias[PG_CUE_ALIAS_CAPACITY];
    const int64_t now = esp_timer_get_time();
    if (!pg_osc_cue(packet, count, alias)) return;
    // The first three stored actions retain their existing names and order.
    const unsigned numeric = pg_osc_slot(alias, PG_CUE_LIMIT, nullptr);
    const unsigned slot = numeric ? numeric : pg_osc_slot(alias, kLegacyGestures, gesture_names);
    if (slot) enqueue_osc(slot - 1, generation, numeric != 0, now);
}

bool pg_sonoff_browse_start(const char *text, size_t length, bool output)
{
    if (!profile_lock || !queue || length > 128 || (output && !text)) return false;
    Profile target{};
    if (text) {
        char request[129];
        memcpy(request, text, length);
        request[length] = 0;
        cJSON *json = cJSON_ParseWithLengthOpts(request, length + 1, nullptr, true);
        in_addr address{};
        const bool valid = cJSON_IsObject(json) && copy_string(json, "ip", target.host, sizeof(target.host)) &&
            inet_pton(AF_INET, target.host, &address) == 1 && address.s_addr &&
            copy_string(json, "mac", target.target_mac, sizeof(target.target_mac)) &&
            strlen(target.target_mac) == 12 && strspn(target.target_mac, "0123456789ABCDEFabcdef") == 12 &&
            read_optional_token(json, target);
        auto *token = cJSON_GetObjectItemCaseSensitive(json, "token");
        if (cJSON_IsString(token)) mbedtls_platform_zeroize(token->valuestring, strlen(token->valuestring));
        cJSON_Delete(json);
        mbedtls_platform_zeroize(request, sizeof(request));
        if (!valid) {
            mbedtls_platform_zeroize(&target, sizeof(target));
            return false;
        }
    }
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    const bool free = !browse_pending(browse.state) && browse.state != Browse::Running;
    const bool accepted = free && (!text || use_saved_token_locked(target));
    if (accepted) {
        cJSON_Delete(browse.items);
        browse.items = nullptr;
        browse.from_web = false;
        browse.target = target;
        browse.expires = esp_timer_get_time() + 10000000;
        browse.state = output ? Browse::Output : (text ? Browse::Media : Browse::Scan);
    }
    xSemaphoreGive(profile_lock);
    mbedtls_platform_zeroize(&target, sizeof(target));
    return accepted;
}

void pg_sonoff_browse_read(unsigned index, char *output, size_t capacity)
{
    snprintf(output, capacity, "{\"index\":%u,\"state\":\"failed\"}", index);
    if (!profile_lock || index > 1024) return;
    xSemaphoreTake(profile_lock, portMAX_DELAY);
    const cJSON *item = browse.state == Browse::Ready ? cJSON_GetArrayItem(browse.items, index) : nullptr;
    const char *state = browse.state == Browse::Ready ? "complete" :
        browse.state == Browse::Time ? "time" : browse.state == Browse::Idle || browse.state == Browse::Failed ? "failed" : "pending";
    if (!item) snprintf(output, capacity, "{\"index\":%u,\"state\":\"%s\"}", index, state);
    else {
        const int prefix = snprintf(output, capacity, "{\"index\":%u,\"state\":\"item\",\"value\":", index);
        if (prefix > 0 && size_t(prefix + 2) < capacity &&
            cJSON_PrintPreallocated(const_cast<cJSON *>(item), output + prefix, capacity - prefix - 1, false)) {
            const size_t end = strlen(output);
            output[end] = '}';
            output[end + 1] = 0;
        } else snprintf(output, capacity, "{\"index\":%u,\"state\":\"failed\"}", index);
    }
    xSemaphoreGive(profile_lock);
}

namespace {
const char *describe_result(Result status)
{
    switch (status) {
    case Result::Mixed: return "Check individual PixLite results";
    case Result::Queued: return "Queued";
    case Result::Saved: return "Configured";
    case Result::WaitingForTime: return "Waiting for site time";
    case Result::Unreachable: return "Wired HTTPS unavailable";
    case Result::Refused: return "Identity, media or action rejected";
    case Result::Stale: return "Cue expired";
    case Result::Superseded: return "Superseded";
    case Result::Busy: return "Busy";
    case Result::Unknown: return "Outcome unknown";
    case Result::Accepted: return "Accepted, confirmation unavailable";
    case Result::Confirmed: return "PixLite status confirmed";
    case Result::MissingMedia: return "File missing. Check the scene or playlist contents.";
    case Result::Partial: return "Playback accepted, intensity unconfirmed";
    default: return "Unconfigured";
    }
}
} // namespace

const char *pg_sonoff_result()
{
    return describe_result(result.load());
}

#endif
