#include "pixlite_wire.h"
#include "pixlite_commands.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "adar_wire.h"
#include "cJSON.h"

enum { PIXLITE_MAX_MINOR = 9, VERSION_MAX_BYTES = 2048, ACK_MAX_BYTES = 16384 };

/* Require a unique key even in a response with additional forward-compatible fields. */
static const cJSON *member(const cJSON *object, const char *name)
{
    const cJSON *found = NULL;
    if (!cJSON_IsObject(object)) return NULL;
    for (const cJSON *child = object->child; child != NULL; child = child->next) {
        if (child->string == NULL || strcmp(child->string, name) != 0) continue;
        if (found != NULL) return NULL;
        found = child;
    }
    return found;
}

static bool safe_json(const char *body, size_t length)
{
    bool quoted = false;
    unsigned depth = 0;
    for (size_t i = 0; i < length; ++i) {
        const char byte = body[i];
        if (!byte) return false;
        if (quoted && byte == '\\') {
            if (i + 1 == length || !body[i + 1] || (length - i >= 6 && memcmp(body + i, "\\u0000", 6) == 0)) return false;
            ++i;
        } else if (byte == '"') {
            quoted = !quoted;
        } else if (!quoted && (byte == '{' || byte == '[')) {
            if (++depth > 6) return false;
        } else if (!quoted && (byte == '}' || byte == ']')) {
            if (depth == 0) return false;
            --depth;
        }
    }
    return depth == 0 && !quoted;
}

static cJSON *parse_json(const char *body, size_t length, size_t limit)
{
    if (body == NULL || length == 0 || length > limit || !safe_json(body, length)) return NULL;
    const char *end = NULL;
    cJSON *json = cJSON_ParseWithLengthOpts(body, length, &end, false);
    while (end != NULL && end < body + length && (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n')) ++end;
    if (end == body + length) return json;
    cJSON_Delete(json);
    return NULL;
}

bool pixlite_is_ws_notification(const char *body, size_t length)
{
    cJSON *json = parse_json(body, length, ACK_MAX_BYTES);
    const char *notify = cJSON_GetStringValue(member(json, "notify"));
    // A disconnect or any message that looks like a reply cannot be skipped.
    const bool unsolicited = notify && (!strcmp(notify, "statusChange") || !strcmp(notify, "configChange") ||
        !strcmp(notify, "fileChange") || !strcmp(notify, "statisticSub")) &&
        !cJSON_GetObjectItemCaseSensitive(json, "resp") && !cJSON_GetObjectItemCaseSensitive(json, "id") &&
        !cJSON_GetObjectItemCaseSensitive(json, "err");
    cJSON_Delete(json);
    return unsolicited;
}

static bool uint16_value(const cJSON *entry, uint16_t *value)
{
    if (!cJSON_IsNumber(entry) || !(entry->valuedouble >= 0 && entry->valuedouble <= UINT16_MAX)) return false;
    *value = (uint16_t)entry->valuedouble;
    return entry->valuedouble == *value;
}

static bool negotiated_minor(const cJSON *versions, uint8_t *minor)
{
    if (!cJSON_IsArray(versions)) return false;
    bool found = false;
    const cJSON *entry;
    cJSON_ArrayForEach(entry, versions) {
        const char *major = cJSON_GetStringValue(member(entry, "maj"));
        if (major == NULL) return false;
        if (strcmp(major, "v1") != 0) continue;
        const cJSON *range = member(entry, "min");
        uint16_t first, last;
        if (found || !cJSON_IsArray(range) || cJSON_GetArraySize(range) != 2 ||
            !uint16_value(cJSON_GetArrayItem(range, 0), &first) ||
            !uint16_value(cJSON_GetArrayItem(range, 1), &last) ||
            first > last || first > PIXLITE_MAX_MINOR) return false;
        *minor = (uint8_t)(last < PIXLITE_MAX_MINOR ? last : PIXLITE_MAX_MINOR);
        found = true;
    }
    return found;
}

bool pixlite_decode_version(const char *body, size_t length, pixlite_version_t *version)
{
    if (version == NULL) return false;
    cJSON *json = parse_json(body, length, VERSION_MAX_BYTES);
    const cJSON *result = member(json, "result");
    const cJSON *family = member(result, "prodFamily");
    const char *response = cJSON_GetStringValue(member(json, "resp"));
    pixlite_version_t decoded = {0};
    bool valid = response != NULL && strcmp(response, "version") == 0 &&
        cJSON_GetObjectItemCaseSensitive(json, "err") == NULL &&
        cJSON_IsNumber(family) && family->valuedouble == ADAR_PIXLITE_MK3_FAMILY &&
        negotiated_minor(member(result, "apiVer"), &decoded.minor);
    const cJSON *operator = member(result, "operUser");
    if (valid && cJSON_GetObjectItemCaseSensitive(result, "operUser") != NULL) {
        const cJSON *enabled = member(operator, "en");
        const cJSON *required = member(operator, "authReqd");
        valid = cJSON_IsBool(enabled) && cJSON_IsBool(required);
        decoded.operator_info_available = valid;
        decoded.operator_enabled = cJSON_IsTrue(enabled);
        decoded.operator_auth_required = cJSON_IsTrue(required);
    }
    cJSON_Delete(json);
    if (valid) *version = decoded;
    return valid;
}

static bool identity_matches(const cJSON *json, const cJSON *device, uint32_t id, const char *mac)
{
    if (mac == NULL || strlen(mac) != 12) return false;
    const char *type = cJSON_GetStringValue(member(json, "resp"));
    const cJSON *correlation = member(json, "id");
    const cJSON *family = member(device, "prodFamily");
    const char *reported = cJSON_GetStringValue(member(device, "macAddr"));
    const size_t length = reported ? strlen(reported) : 0;
    const bool hyphenated = length == 17;
    bool matches = type != NULL && strcmp(type, "constantRead") == 0 &&
        cJSON_GetObjectItemCaseSensitive(json, "err") == NULL &&
        cJSON_IsNumber(correlation) && correlation->valuedouble == id &&
        cJSON_IsNumber(family) && family->valuedouble == ADAR_PIXLITE_MK3_FAMILY &&
        (length == 12 || hyphenated);
    for (size_t i = 0; matches && i < 6; ++i) {
        const size_t offset = (hyphenated ? 3 : 2) * i;
        for (size_t j = 0; j < 2; ++j) {
            const char digit = reported[offset + j];
            const char upper = digit >= 'a' && digit <= 'f' ? (char)(digit - ('a' - 'A')) : digit;
            if (strchr("0123456789ABCDEF", upper) == NULL || upper != mac[2 * i + j]) matches = false;
        }
        if (hyphenated && i < 5 && reported[offset + 2] != '-') matches = false;
    }
    return matches;
}

bool pixlite_decode_power_identity(const char *body, size_t length, uint32_t id, const char *mac,
    pixlite_power_capability_t *capability)
{
    cJSON *json = parse_json(body, length, VERSION_MAX_BYTES);
    const cJSON *device = member(member(member(json, "result"), "constant"), "dev");
    const bool matches = identity_matches(json, device, id, mac);
    if (capability) {
        *capability = (pixlite_power_capability_t){0};
        const char *model = cJSON_GetStringValue(member(device, "prodName"));
        const bool a4 = model && strcmp(model, "PixLite A4-S Mk3") == 0;
        const bool a16 = model && strcmp(model, "PixLite A16-S Mk3") == 0;
        uint16_t ports, banks;
        if (matches && (a4 || a16) && cJSON_IsTrue(member(device, "pwrOut")) &&
            uint16_value(member(device, "pixPorts"), &ports) && ports == (a4 ? 4 : 16) &&
            uint16_value(member(device, "pwrBanksIn"), &banks) && banks <= PIXLITE_MAX_POWER_BANKS) {
            *capability = (pixlite_power_capability_t){.ports = ports, .banks = banks, .electronic_fuse = a4,
                .port_voltage = cJSON_IsTrue(member(device, "pwrPixVolts"))};
        }
    }
    cJSON_Delete(json);
    return matches;
}

bool pixlite_identity_matches(const char *body, size_t length, uint32_t id, const char *mac)
{
    return pixlite_decode_power_identity(body, length, id, mac, NULL);
}

pixlite_catalogue_result_t pixlite_decode_catalogue(const char *body, size_t length, uint32_t id, cJSON **files)
{
    if (files == NULL) return PIXLITE_CATALOGUE_UNAVAILABLE;
    *files = NULL;
    if (length > PIXLITE_CATALOGUE_BYTES) return PIXLITE_CATALOGUE_LIMIT;
    cJSON *json = parse_json(body, length, PIXLITE_CATALOGUE_BYTES);
    pixlite_catalogue_result_t outcome = PIXLITE_CATALOGUE_UNAVAILABLE;
    const char *type = cJSON_GetStringValue(member(json, "resp"));
    const cJSON *correlation = member(json, "id");
    if (id == 0 || type == NULL || strcmp(type, "fileList") != 0 ||
        !cJSON_IsNumber(correlation) || correlation->valuedouble != id) goto done;
    if (cJSON_GetObjectItemCaseSensitive(json, "err") != NULL) {
        uint16_t code;
        const cJSON *error = member(json, "err");
        if (cJSON_GetObjectItemCaseSensitive(json, "result") == NULL &&
            uint16_value(member(error, "code"), &code) && cJSON_IsString(member(error, "msg"))) {
            outcome = code == 14 ? PIXLITE_CATALOGUE_NO_CARD :
                code == 7 ? PIXLITE_CATALOGUE_BUSY : PIXLITE_CATALOGUE_REFUSED;
        }
        goto done;
    }
    const cJSON *rows = member(member(json, "result"), "files");
    if (!cJSON_IsArray(rows)) goto done;
    if (cJSON_GetArraySize(rows) > PIXLITE_MAX_MEDIA) {
        outcome = PIXLITE_CATALOGUE_LIMIT;
        goto done;
    }
    cJSON *catalogue = cJSON_CreateArray();
    if (catalogue == NULL) goto done;
    const cJSON *row;
    cJSON_ArrayForEach(row, rows) {
        const char *name = cJSON_GetStringValue(member(row, "file"));
        const char *attribute = cJSON_GetStringValue(member(row, "attr"));
        const cJSON *size = member(row, "size");
        if (!pixlite_valid_media_name(name) || !attribute || (attribute[0] != 'h' && attribute[0] != 'v') ||
            !cJSON_IsNumber(size) || !(size->valuedouble >= 0 && size->valuedouble <= 9007199254740991.0) ||
            (double)(uint64_t)size->valuedouble != size->valuedouble) goto invalid_rows;
        for (const cJSON *previous = rows->child; previous != row; previous = previous->next) {
            if (strcmp(cJSON_GetStringValue(member(previous, "file")), name) == 0) goto invalid_rows;
        }
        cJSON *entry = cJSON_CreateObject();
        if (!entry || !cJSON_AddStringToObject(entry, "name", name) ||
            !cJSON_AddNumberToObject(entry, "size", size->valuedouble) ||
            !cJSON_AddBoolToObject(entry, "visible", attribute[0] == 'v') ||
            !cJSON_AddItemToArray(catalogue, entry)) {
            cJSON_Delete(entry);
            goto invalid_rows;
        }
    }
    *files = catalogue;
    outcome = PIXLITE_CATALOGUE_COMPLETE;
    goto done;
invalid_rows:
    cJSON_Delete(catalogue);
done:
    cJSON_Delete(json);
    return outcome;
}

static const char *known_value(const cJSON *entry, const char *const *options, size_t count)
{
    const char *value = cJSON_GetStringValue(entry);
    if (value != NULL) {
        for (size_t i = 0; i < count; ++i) if (strcmp(value, options[i]) == 0) return options[i];
    }
    return NULL;
}

static bool playback_status(const cJSON *object, pixlite_status_t *status)
{
    static const char *const operations[] = {"File", "Blank", "Freeze", "Color"};
    const cJSON *params = member(object, "params");
    const cJSON *state = member(object, "state");
    if ((cJSON_GetObjectItemCaseSensitive(object, "params") && !cJSON_IsObject(params)) ||
        (cJSON_GetObjectItemCaseSensitive(object, "state") && !cJSON_IsObject(state))) return false;
    if (params != NULL) {
        status->operation = known_value(member(params, "op"), operations, sizeof(operations) / sizeof(*operations));
        if (status->operation == NULL) return false;
        if (strcmp(status->operation, "File") == 0) {
            const cJSON *filename = member(params, "file");
            if (filename) {
                const char *file = cJSON_GetStringValue(filename);
                if (!file || (*file && !pixlite_valid_media_name(file))) return false;
                strcpy(status->file, file);
            }
            if (cJSON_GetObjectItemCaseSensitive(params, "cnt")) {
                if (!uint16_value(member(params, "cnt"), &status->count)) return false;
                status->has_count = true;
            }
        } else if (strcmp(status->operation, "Color") == 0) {
            const cJSON *resolution = member(params, "colorRes");
            const char *text = cJSON_GetStringValue(resolution);
            if (cJSON_GetObjectItemCaseSensitive(params, "colorRes")) {
                if (!text || (strcmp(text, "8Bit") != 0 && strcmp(text, "16Bit") != 0)) return false;
                status->colour_16bit = strcmp(text, "16Bit") == 0;
            }
            const cJSON *colours = member(params, "color");
            if (cJSON_GetObjectItemCaseSensitive(params, "color")) {
                const int count = cJSON_GetArraySize(colours);
                if (!cJSON_IsArray(colours) || count < 3 || count > 5) return false;
                for (int i = 0; i < count; ++i) {
                    if (!uint16_value(cJSON_GetArrayItem(colours, i), &status->colour[i]) ||
                        (!status->colour_16bit && status->colour[i] > 255)) return false;
                }
                status->has_colour = true;
                status->colour_count = (unsigned)count;
            }
        }
    }
    if (cJSON_GetObjectItemCaseSensitive(state, "err")) {
        const cJSON *error = member(state, "err");
        if (!uint16_value(member(error, "code"), &status->error_code) ||
            !cJSON_IsString(member(error, "msg"))) return false;
        status->has_error = true;
    }
    if (cJSON_GetObjectItemCaseSensitive(state, "paus")) {
        const cJSON *pause = member(state, "paus");
        if (!cJSON_IsBool(pause)) return false;
        status->has_pause = true;
        status->paused = cJSON_IsTrue(pause);
    }
    if (cJSON_GetObjectItemCaseSensitive(state, "cont")) {
        const cJSON *continuous = member(state, "cont");
        if (!cJSON_IsBool(continuous)) return false;
        status->has_continuous = true;
        status->continuous = cJSON_IsTrue(continuous);
    }
    if (status->file[0] && strcmp(status->file + strlen(status->file) - 3, ".pl") == 0 &&
        cJSON_GetObjectItemCaseSensitive(state, "op")) {
        const char *operation = known_value(member(state, "op"), operations, sizeof(operations) / sizeof(*operations));
        if (operation == NULL) return false;
        if (strcmp(operation, "File") == 0) {
            const char *item = cJSON_GetStringValue(member(state, "file"));
            if (!pixlite_valid_media_name(item)) return false;
            strcpy(status->playlist_item, item);
        }
    }
    return true;
}

bool pixlite_decode_status(const char *body, size_t length, uint32_t id, pixlite_status_t *status)
{
    if (id == 0 || status == NULL) return false;
    static const char *const modes[] = {"live", "testData", "playback", "record"};
    cJSON *json = parse_json(body, length, PIXLITE_STATUS_BYTES);
    const char *type = cJSON_GetStringValue(member(json, "resp"));
    const cJSON *correlation = member(json, "id");
    const cJSON *object = member(member(json, "result"), "status");
    pixlite_status_t decoded = {.mode = known_value(member(object, "mode"), modes, sizeof(modes) / sizeof(*modes))};
    const bool valid = type != NULL && strcmp(type, "statusRead") == 0 &&
        cJSON_GetObjectItemCaseSensitive(json, "err") == NULL &&
        cJSON_IsNumber(correlation) && correlation->valuedouble == id && decoded.mode != NULL &&
        (strcmp(decoded.mode, "playback") != 0 || playback_status(object, &decoded));
    cJSON_Delete(json);
    if (valid) *status = decoded;
    return valid;
}

static bool valid_pixel_type(const char *text)
{
    if (!text) return false;
    for (size_t i = 0; i < 64; ++i) {
        if (!text[i]) return i > 0 && text[0] != ' ' && text[i - 1] != ' ';
        if ((unsigned char)text[i] < 32 || (unsigned char)text[i] > 126) return false;
    }
    return false;
}

bool pixlite_decode_colour_layout(const char *body, size_t length, uint32_t id, pixlite_colour_layout_t *layout)
{
    if (!id || !layout) return false;
    cJSON *json = parse_json(body, length, 2048);
    const char *response = cJSON_GetStringValue(member(json, "resp"));
    const cJSON *result = member(json, "result");
    const cJSON *pixels = member(member(result, "config"), "pix");
    const char *type = cJSON_GetStringValue(member(pixels, "pixType"));
    const char *colours = cJSON_GetStringValue(member(pixels, "colorType"));
    const cJSON *correlation = member(json, "id");
    unsigned channels = colours && strcmp(colours, "RGB") == 0 ? 3 :
        colours && strcmp(colours, "RGBW") == 0 ? 4 : colours && strcmp(colours, "RGBWX") == 0 ? 5 : 0;
    const bool valid = response && strcmp(response, "configRead") == 0 &&
        !cJSON_GetObjectItemCaseSensitive(json, "err") && cJSON_IsNumber(correlation) && correlation->valuedouble == id &&
        cJSON_IsBool(member(result, "saved")) && channels && valid_pixel_type(type);
    if (valid) {
        *layout = (pixlite_colour_layout_t){.channels = channels};
        strcpy(layout->pixel_type, type);
    }
    cJSON_Delete(json);
    return valid;
}

bool pixlite_colour_layout_matches(const pixlite_colour_layout_t *a, const pixlite_colour_layout_t *b)
{
    return a && b && a->channels >= 3 && a->channels <= 5 && a->channels == b->channels &&
        valid_pixel_type(a->pixel_type) && valid_pixel_type(b->pixel_type) && strcmp(a->pixel_type, b->pixel_type) == 0;
}

bool pixlite_valid_colour(const pixlite_colour_selection_t *selection)
{
    if (!selection || !pixlite_colour_layout_matches(&selection->layout, &selection->layout) || selection->rgb_level>65535) return false;
    for (size_t i = 0; i < 5; ++i) {
        if (selection->values[i] > panel_colour_max(selection->colour_16bit ? 16 : 8) || (i >= selection->layout.channels && selection->values[i] != 0)) return false;
    }
    return true;
}

size_t pixlite_colour_request(uint32_t id, const pixlite_colour_selection_t *selection, char *output, size_t capacity)
{
    if (!id || !output || !capacity || !pixlite_valid_colour(selection)) return 0;
    cJSON *json = cJSON_CreateObject();
    const bool request = json && cJSON_AddStringToObject(json, "req", "modePlayback") && cJSON_AddNumberToObject(json, "id", id);
    cJSON *params = request ? cJSON_AddObjectToObject(json, "params") : NULL;
    // PixLite firmware 4.0.0 expects modePlayback keys in the API table order.
    const bool operation = params && cJSON_AddStringToObject(params, "op", "Color");
    cJSON *colours = operation ? cJSON_AddArrayToObject(params, "color") : NULL;
    bool valid = colours && cJSON_AddStringToObject(params, "colorRes", selection->colour_16bit ? "16Bit" : "8Bit") &&
        cJSON_AddNumberToObject(params, "durMs", 0) && cJSON_AddNumberToObject(params, "fadeMs", 0);
    for (size_t i = 0; valid && i < selection->layout.channels; ++i) {
        cJSON *value = cJSON_CreateNumber(panel_colour_value(selection->values[i],i,selection->rgb_level));
        valid = value && cJSON_AddItemToArray(colours, value);
        if (!valid) cJSON_Delete(value);
    }
    size_t length = 0;
    if (valid && capacity <= INT32_MAX && cJSON_PrintPreallocated(json, output, (int)capacity, false)) length = strlen(output);
    cJSON_Delete(json);
    return length;
}

bool pixlite_status_matches_colour(const pixlite_status_t *status, const pixlite_colour_selection_t *selection)
{
    if (!status || !pixlite_valid_colour(selection) || !status->mode || strcmp(status->mode, "playback") ||
        !status->operation || strcmp(status->operation, "Color") || !status->has_colour || status->colour_16bit != selection->colour_16bit ||
        status->colour_count != selection->layout.channels || status->has_error ||
        !status->has_continuous || !status->continuous || (status->has_pause && status->paused)) return false;
    for (size_t i = 0; i < selection->layout.channels; ++i) if (status->colour[i] != panel_colour_value(selection->values[i],i,selection->rgb_level)) return false;
    return true;
}

static int intensity_output_index(const char *output)
{
    if (!output) return -1;
    if (strcmp(output, "Pix") == 0) return 0;
    if (strncmp(output, "Aux:", 4) == 0 && output[4] >= '1' && output[4] <= '8' && output[5] == 0)
        return output[4] - '0';
    return -1;
}

bool pixlite_decode_intensity(const char *body, size_t length, uint32_t id, pixlite_intensity_t *intensity)
{
    if (!id || !intensity) return false;
    cJSON *json = parse_json(body, length, PIXLITE_STATUS_BYTES);
    const char *type = cJSON_GetStringValue(member(json, "resp"));
    const cJSON *correlation = member(json, "id");
    const cJSON *rows = member(member(member(json, "result"), "status"), "outInt");
    pixlite_intensity_t decoded = {0};
    const int count = cJSON_IsArray(rows) ? cJSON_GetArraySize(rows) : 0;
    bool valid = type && strcmp(type, "statusRead") == 0 && cJSON_IsNumber(correlation) &&
        correlation->valuedouble == id && !cJSON_GetObjectItemCaseSensitive(json, "err") &&
        count > 0 && count <= PIXLITE_INTENSITY_OUTPUTS;
    const cJSON *row;
    cJSON_ArrayForEach(row, rows) {
        if (!valid) break;
        const int index = intensity_output_index(cJSON_GetStringValue(member(row, "out")));
        const char *priority = cJSON_GetStringValue(member(row, "progPri"));
        const cJSON *factors = member(row, "fc");
        uint16_t live, programmed;
        valid = index >= 0 && !decoded.outputs[index].present && priority &&
            (strcmp(priority, "Hi") == 0 || strcmp(priority, "Lo") == 0) &&
            cJSON_IsArray(factors) && cJSON_GetArraySize(factors) == 2 &&
            uint16_value(cJSON_GetArrayItem(factors, 0), &live) && live <= UINT8_MAX &&
            uint16_value(cJSON_GetArrayItem(factors, 1), &programmed) && programmed <= UINT8_MAX;
        if (valid) decoded.outputs[index] = (pixlite_intensity_output_t){.present = true,
            .high_priority = strcmp(priority, "Hi") == 0, .live_factor = (uint8_t)live, .programmed_factor = (uint8_t)programmed};
    }
    cJSON_Delete(json);
    if (valid) *intensity = decoded;
    return valid;
}

static unsigned intensity_factor(unsigned percent)
{
    return (percent * UINT8_MAX + 50) / 100;
}

size_t pixlite_intensity_fade_request(uint32_t id, unsigned output, bool release, unsigned percent,
                                     uint32_t duration_ms, char *buffer, size_t capacity)
{
    if (!id || output >= PIXLITE_INTENSITY_OUTPUTS || percent > 100 || !buffer || !capacity) return 0;
    char name[] = "Aux:0";
    name[4] = (char)('0' + output);
    const char *port = output ? name : "Pix";
    const int length = release
        ? snprintf(buffer, capacity, "{\"req\":\"progInt\",\"id\":%lu,\"params\":{\"item\":[{\"out\":\"%s\",\"op\":\"Lo\"}]}}",
            (unsigned long)id, port)
        : snprintf(buffer, capacity, "{\"req\":\"progInt\",\"id\":%lu,\"params\":{\"item\":[{\"out\":\"%s\",\"op\":\"HiSet\",\"fc\":%u,\"durMs\":%lu}]}}",
            (unsigned long)id, port, intensity_factor(percent), (unsigned long)duration_ms);
    return length > 0 && (size_t)length < capacity ? (size_t)length : 0;
}

size_t pixlite_intensity_request(uint32_t id, unsigned output, bool release, unsigned percent,
                                char *buffer, size_t capacity)
{
    return pixlite_intensity_fade_request(id, output, release, percent, 0, buffer, capacity);
}

bool pixlite_intensity_matches(const pixlite_intensity_t *before, const pixlite_intensity_t *after,
                               unsigned output, bool release, unsigned percent)
{
    if (!before || !after || output >= PIXLITE_INTENSITY_OUTPUTS || percent > 100 || !before->outputs[output].present) return false;
    for (unsigned i = 0; i < PIXLITE_INTENSITY_OUTPUTS; ++i) {
        const pixlite_intensity_output_t *old = &before->outputs[i], *now = &after->outputs[i];
        if (old->present != now->present) return false;
        if (!old->present) continue;
        const bool high = i == output ? !release : old->high_priority;
        const unsigned factor = i == output && !release ? intensity_factor(percent) : old->programmed_factor;
        if (now->high_priority != high || now->programmed_factor != factor) return false;
    }
    return true;
}

static void statistic_address(const cJSON *network, const char *key, char address[16])
{
    const char *text = cJSON_GetStringValue(member(network, key));
    if (text == NULL || strlen(text) >= 16) return;
    const char *p = text;
    for (unsigned i = 0; i < 4; ++i) {
        if (*p < '0' || *p > '9') return;
        if (*p == '0' && p[1] >= '0' && p[1] <= '9') return;
        unsigned octet = 0;
        do {
            octet = octet * 10 + (unsigned)(*p++ - '0');
            if (octet > 255) return;
        } while (*p >= '0' && *p <= '9');
        if (*p++ != (i == 3 ? '\0' : '.')) return;
    }
    strcpy(address, text);
}

static void statistic_ports(const cJSON *object, pixlite_statistics_t *statistics)
{
    const cJSON *external = member(member(object, "eth"), "extp");
    const cJSON *links = member(external, "linkUp");
    const int count = cJSON_IsArray(links) ? cJSON_GetArraySize(links) : 0;
    if (count <= 0 || count > PIXLITE_MAX_DIAGNOSTIC_PORTS) return;
    const cJSON *speeds = member(external, "linkSpeed");
    const cJSON *duplex = member(external, "linkFullDup");
    if (!cJSON_IsArray(speeds) || cJSON_GetArraySize(speeds) != count) speeds = NULL;
    if (!cJSON_IsArray(duplex) || cJSON_GetArraySize(duplex) != count) duplex = NULL;
    statistics->port_count = (size_t)count;
    for (int i = 0; i < count; ++i) {
        pixlite_port_statistics_t *port = &statistics->ports[i];
        const cJSON *link = cJSON_GetArrayItem(links, i);
        port->has_link = cJSON_IsBool(link);
        port->link_up = cJSON_IsTrue(link);
        if (!port->link_up) continue;
        uint16_t speed;
        if (uint16_value(cJSON_GetArrayItem(speeds, i), &speed) &&
            (speed == 10 || speed == 100 || speed == 1000)) port->speed = speed;
        const cJSON *full = cJSON_GetArrayItem(duplex, i);
        port->has_duplex = cJSON_IsBool(full);
        port->full_duplex = cJSON_IsTrue(full);
    }
}

static const cJSON *statistic_object(const cJSON *json, uint32_t id)
{
    const char *type = cJSON_GetStringValue(member(json, "resp"));
    const cJSON *correlation = member(json, "id");
    const cJSON *object = member(member(json, "result"), "statistic");
    return id && type && strcmp(type, "statisticRead") == 0 &&
        cJSON_IsNumber(correlation) && correlation->valuedouble == id &&
        cJSON_GetObjectItemCaseSensitive(json, "err") == NULL && cJSON_IsObject(object) ? object : NULL;
}

bool pixlite_decode_statistics(const char *body, size_t length, uint32_t id, pixlite_statistics_t *statistics)
{
    if (statistics == NULL) return false;
    cJSON *json = parse_json(body, length, PIXLITE_STATISTICS_BYTES);
    const cJSON *object = statistic_object(json, id);
    if (object) {
        pixlite_statistics_t decoded = {0};
        const cJSON *network = member(object, "net");
        const cJSON *device = member(object, "dev");
        statistic_address(network, "ipAddr", decoded.address);
        statistic_address(network, "netmask", decoded.netmask);
        statistic_address(network, "gateway", decoded.gateway);
        const cJSON *temperature = member(member(device, "temp"), "current");
        const cJSON *cpu = member(device, "cpu");
        if (cJSON_IsNumber(temperature) && isfinite(temperature->valuedouble)) {
            decoded.has_temperature = true;
            decoded.temperature = temperature->valuedouble;
        }
        if (cJSON_IsNumber(cpu) && cpu->valuedouble >= 0 && cpu->valuedouble <= 100) {
            decoded.has_cpu = true;
            decoded.cpu = cpu->valuedouble;
        }
        statistic_ports(object, &decoded);
        *statistics = decoded;
    }
    const bool valid = object != NULL;
    cJSON_Delete(json);
    return valid;
}

static const cJSON *power_array(const cJSON *object, const char *name, unsigned count)
{
    const cJSON *array = member(object, name);
    return cJSON_IsArray(array) && cJSON_GetArraySize(array) == (int)count ? array : NULL;
}

static pixlite_power_reading_t power_reading(const cJSON *array, unsigned index)
{
    pixlite_power_reading_t reading = {0};
    reading.known = uint16_value(cJSON_GetArrayItem(array, (int)index), &reading.value);
    return reading;
}

static pixlite_fuse_state_t power_fuse(const cJSON *states, const cJSON *fuses, unsigned index, bool electronic)
{
    if (states) {
        const char *state = cJSON_GetStringValue(cJSON_GetArrayItem(states, (int)index));
        if (state && strcmp(state, "Good") == 0) return PIXLITE_FUSE_ACTIVE;
        if (state && strcmp(state, "Inactv") == 0) return PIXLITE_FUSE_NO_BANK_POWER;
        if (state && electronic && strcmp(state, "OvrCur") == 0) return PIXLITE_FUSE_OVERCURRENT;
        if (state && !electronic && strcmp(state, "FuseBlwn") == 0) return PIXLITE_FUSE_BLOWN;
        return PIXLITE_FUSE_UNKNOWN;
    }
    const cJSON *good = cJSON_GetArrayItem(fuses, (int)index);
    if (cJSON_IsTrue(good)) return PIXLITE_FUSE_ACTIVE;
    if (cJSON_IsFalse(good)) return electronic ? PIXLITE_FUSE_INACTIVE : PIXLITE_FUSE_BLOWN;
    return PIXLITE_FUSE_UNKNOWN;
}

bool pixlite_decode_power(const char *body, size_t length, uint32_t id,
    const pixlite_power_capability_t *capability, pixlite_power_t *power)
{
    if (!power || !capability || !capability->ports || capability->ports > PIXLITE_MAX_POWER_PORTS ||
        capability->banks > PIXLITE_MAX_POWER_BANKS) return false;
    cJSON *json = parse_json(body, length, PIXLITE_STATISTICS_BYTES);
    const cJSON *object = statistic_object(json, id);
    const bool valid = object != NULL;
    if (valid) {
        *power = (pixlite_power_t){.capability = *capability};
        const cJSON *banks = power_array(member(object, "dev"), "bankVolt", capability->banks);
        const cJSON *ports = member(object, "pixPwrOuts");
        const cJSON *current = power_array(ports, "current", capability->ports);
        const cJSON *voltage = capability->port_voltage ? power_array(ports, "voltage", capability->ports) : NULL;
        const cJSON *states = power_array(ports, "stat", capability->ports);
        const cJSON *state_field = member(ports, "stat");
        /* An invalid modern state vector cannot turn into a healthy legacy reading. */
        const bool legacy = cJSON_IsNull(state_field) ||
            (cJSON_IsObject(ports) && !cJSON_GetObjectItemCaseSensitive(ports, "stat"));
        const cJSON *fuses = legacy ? power_array(ports, "fuseGood", capability->ports) : NULL;
        for (unsigned i = 0; i < capability->banks; ++i) power->bank_mv[i] = power_reading(banks, i);
        for (unsigned i = 0; i < capability->ports; ++i) {
            power->ports[i] = (pixlite_power_port_t){.current_ma = power_reading(current, i),
                .voltage_mv = power_reading(voltage, i), .fuse = power_fuse(states, fuses, i, capability->electronic_fuse)};
        }
    }
    cJSON_Delete(json);
    return valid;
}

bool pixlite_status_matches_file(const pixlite_status_t *status, const char *file, bool loop)
{
    if (!status || !pixlite_valid_media_name(file) || !status->mode || strcmp(status->mode, "playback") != 0 ||
        !status->operation || strcmp(status->operation, "File") != 0 || strcmp(status->file, file) != 0 ||
        !status->has_count || status->count != (loop ? 0 : 1) ||
        !status->has_continuous || status->continuous != loop || status->has_error || status->paused) return false;
    return status->has_pause || strcmp(file + strlen(file) - 3, ".pl") == 0;
}

size_t pixlite_file_request(uint32_t id, const char *filename, bool loop,
                            char *output, size_t capacity)
{
    if (!pixlite_valid_media_name(filename)) return 0;
    _Static_assert((unsigned)PIXLITE_MEDIA_NAME_BYTES <= (unsigned)PG_MEDIA_NAME_CAPACITY, "Cue filename does not fit");
    pg_cue_t cue = {.kind = PG_CUE_FILE, .loop = loop};
    memcpy(cue.filename, filename, strlen(filename) + 1);
    return pg_encode_cue(&cue, id, output, capacity);
}

static pixlite_ack_t action_ack(const char *body, size_t length, uint32_t id, const char *command,
    bool has_status, uint16_t *error_code)
{
    if (error_code) *error_code = 0;
    if (id == 0 || command == NULL) return PIXLITE_ACK_UNKNOWN;
    cJSON *json = parse_json(body, length, ACK_MAX_BYTES);
    const cJSON *message_id = member(json, "id");
    const char *response = cJSON_GetStringValue(member(json, "resp"));
    const cJSON *result = member(json, "result");
    const cJSON *error = member(json, "err");
    pixlite_ack_t status = PIXLITE_ACK_UNKNOWN;
    if (response != NULL && strcmp(response, command) == 0 &&
        cJSON_IsNumber(message_id) && message_id->valuedouble == id) {
        if ((has_status ? cJSON_IsObject(member(result, "status")) : !cJSON_GetObjectItemCaseSensitive(json, "result")) &&
            cJSON_GetObjectItemCaseSensitive(json, "err") == NULL) {
            status = PIXLITE_ACK_ACCEPTED;
        } else if (cJSON_GetObjectItemCaseSensitive(json, "result") == NULL) {
            uint16_t code;
            if (uint16_value(member(error, "code"), &code) &&
                cJSON_IsString(member(error, "msg"))) {
                if (error_code) *error_code = code;
                status = PIXLITE_ACK_REJECTED;
            }
        }
    }
    cJSON_Delete(json);
    return status;
}

pixlite_ack_t pixlite_mode_ack(const char *body, size_t length, uint32_t id, const char *command, uint16_t *error_code)
{
    return action_ack(body, length, id, command, true, error_code);
}

pixlite_ack_t pixlite_intensity_ack(const char *body, size_t length, uint32_t id)
{
    return action_ack(body, length, id, "progInt", false, NULL);
}
