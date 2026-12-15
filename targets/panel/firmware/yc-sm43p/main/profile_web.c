#include "profile_web.h"
#ifdef ESP_PLATFORM
#include "panel_osc.h"
#include "gateway_release.h"
#include "lwip/sockets.h"
#endif
#include "panel_memory.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "adar_discovery.h"
#include "adar_control.h"
#include "board_ethernet_ch390.h"
#include "cJSON.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/base64.h"
#include "mbedtls/platform_util.h"
#include "panel_profile.h"
#include "panel_network.h"
#include "panel_network_store.h"
#include "panel_network_web.h"
#include "esp_random.h"
#include "pixlite_verify.h"
#include "profile_auth.h"
#include "panel_logo.h"
#include "panel_identify.h"
#include "panel_services.h"
#include "profile_identity.h"
#include "web_preview.h"
#ifdef ADVATEK_OTA_WEB_BENCH
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "ota_slot.h"
#endif

extern const char profile_html[] asm("_binary_profile_html_start");
extern const char profile_js[] asm("_binary_profile_js_start");

static esp_err_t respond(httpd_req_t *request, const char *status, const char *message)
{
    httpd_resp_set_status(request, status);
    httpd_resp_set_type(request, "text/plain; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_sendstr(request, message);
}

static bool header_equals(httpd_req_t *request, const char *name, const char *expected)
{
    char value[80];
    return httpd_req_get_hdr_value_str(request, name, value, sizeof(value)) == ESP_OK &&
           strcmp(value, expected) == 0;
}

static bool trusted_origin(httpd_req_t *request)
{
    esp_netif_t *interface = esp_netif_get_handle_from_ifkey("ETH_DEF");
    esp_netif_ip_info_t info = {0};
    if (!interface || !board_ethernet_ch390_link_up() || esp_netif_get_ip_info(interface, &info) != ESP_OK ||
        !info.ip.addr) return false;
    char address[16], origin[24], explicit_port[20];
    snprintf(address, sizeof(address), IPSTR, IP2STR(&info.ip));
    snprintf(origin, sizeof(origin), "http://%s", address);
    snprintf(explicit_port, sizeof(explicit_port), "%s:80", address);
    return header_equals(request, "Origin", origin) &&
        (header_equals(request, "Host", address) || header_equals(request, "Host", explicit_port));
}

static const char *auth_error(httpd_req_t *request, unsigned *generation)
{
    char header[64];
    if (httpd_req_get_hdr_value_str(request, "Authorization", header, sizeof(header)) != ESP_OK) {
        return "401 Unauthorized";
    }
    unsigned char decoded[32] = {0};
    size_t length = 0;
    const bool decoded_ok = strncmp(header, "Basic ", 6) == 0 &&
        mbedtls_base64_decode(decoded, sizeof(decoded), &length,
            (const unsigned char *)header + 6, strlen(header + 6)) == 0 &&
        length > 6 && memcmp(decoded, "admin:", 6) == 0;
    const profile_auth_result_t result = profile_auth_attempt(
        decoded_ok ? decoded + 6 : NULL, decoded_ok ? length - 6 : 0, generation);
    mbedtls_platform_zeroize(decoded, sizeof(decoded));
    mbedtls_platform_zeroize(header, sizeof(header));
    if (result == PROFILE_AUTH_ACCEPTED) return NULL;
    if (result == PROFILE_AUTH_COOLDOWN) return "429 Too Many Requests";
    if (result == PROFILE_AUTH_UNAVAILABLE) return "503 Service Unavailable";
    return "401 Unauthorized";
}

static bool add_saved_colour(cJSON *playback, const profile_cue_colour_t *saved)
{
    if (!saved) return cJSON_AddNullToObject(playback, "colour") != NULL;
    cJSON *colour = cJSON_AddObjectToObject(playback, "colour");
    if (!colour || !cJSON_AddStringToObject(colour, "pixelType", saved->pixel_type) ||
        !cJSON_AddNumberToObject(colour, "channels", saved->channels) ||
        !cJSON_AddStringToObject(colour, "whiteMode", saved->white_mode == PROFILE_COLOUR_RAW ? "raw" : "warm-cool")) return false;
    if ((saved->bits || saved->rgb_level) && (!cJSON_AddStringToObject(colour,"colorRes",saved->bits == 16 ? "16Bit" : "8Bit") ||
        !cJSON_AddNumberToObject(colour,"rgbLevel",panel_rgb_level(saved->rgb_level)))) return false;
    cJSON *values = cJSON_AddArrayToObject(colour, "values");
    if (!values) return false;
    for (size_t channel = 0; channel < saved->channels; ++channel)
        if (!cJSON_AddItemToArray(values, cJSON_CreateNumber(saved->values[channel]))) return false;
    return true;
}

static bool add_group_playback(cJSON *cue, const panel_profile_t *profile, const profile_cue_playback_t *binding, size_t slot)
{
    const profile_group_t *group = panel_profile_cue_group(profile, slot);
    if (!group || !binding) return cJSON_AddNullToObject(cue, "groupPlayback") != NULL;
    cJSON *playback = cJSON_AddObjectToObject(cue, "groupPlayback");
    if (!playback || !cJSON_AddStringToObject(playback, "group", group->id) ||
        !cJSON_AddStringToObject(playback, "kind", panel_profile_cue_kind(binding->mode)) ||
        !cJSON_AddBoolToObject(playback, "loop", binding->mode == PROFILE_CUE_FILE_LOOP)) return false;
    if (binding->mode <= PROFILE_CUE_FILE_LOOP) {
        if (!cJSON_AddStringToObject(playback, "mediaType", profile->group_media[slot] ? "playlist" : "scene")) return false;
        cJSON *files = cJSON_AddArrayToObject(playback, "files");
        if (!files) return false;
        for (size_t member = 0; member < profile->controller_count; ++member) {
            if (!(group->members & (1u << member))) continue;
            cJSON *entry = cJSON_CreateObject();
            if (!entry || !cJSON_AddItemToArray(files, entry)) { cJSON_Delete(entry); return false; }
            if (!cJSON_AddStringToObject(entry, "mac", profile->controllers[member].mac) ||
                !cJSON_AddStringToObject(entry, "file", profile->group_files[slot][member])) return false;
        }
    } else if (!cJSON_AddNullToObject(playback, "mediaType") || !cJSON_AddNullToObject(playback, "files")) return false;
    return add_saved_colour(playback, binding->mode == PROFILE_CUE_COLOUR ? &profile->colours[slot] : NULL);
}

static cJSON *profile_json(const panel_profile_t *profile)
{
    cJSON *json = cJSON_CreateObject();
    if (json == NULL ||
        cJSON_AddNumberToObject(json, "schemaVersion", profile->schema_version) == NULL ||
        cJSON_AddNumberToObject(json, "revision", profile->revision) == NULL ||
        cJSON_AddNumberToObject(json, "homePage", profile->home_page) == NULL ||
        cJSON_AddNumberToObject(json, "brightness", profile->brightness) == NULL ||
        cJSON_AddNumberToObject(json, "idleMinutes", profile->idle_minutes) == NULL ||
        cJSON_AddBoolToObject(json, "wakeEnabled", profile->wake_enabled) == NULL ||
        cJSON_AddBoolToObject(json, "powerPageEnabled", profile->power_page_enabled) == NULL ||
        cJSON_AddBoolToObject(json, "colourPageEnabled", profile->colour_page_enabled) == NULL ||
        cJSON_AddStringToObject(json, "wakeTitle", profile->wake_title) == NULL) {
        cJSON_Delete(json);
        return NULL;
    }
    char interface_accent[8];
    snprintf(interface_accent,sizeof(interface_accent),"#%06lX",(unsigned long)panel_profile_accent(profile));
    if (!cJSON_AddStringToObject(json,"interfaceAccent",interface_accent)) goto fail;
    if(profile->language>2 || !cJSON_AddStringToObject(json,"language",(const char*[]){"en-US","fr","es"}[profile->language]))goto fail;
    cJSON *presets = cJSON_AddArrayToObject(json, "colourPresets");
    if (!presets) goto fail;
    for (unsigned i = 0; i < 3; ++i) {
        char hex[8];snprintf(hex,sizeof(hex),"#%06lX",(unsigned long)panel_profile_colour_preset(profile,i));
        cJSON *colour = cJSON_CreateString(hex);
        if (!colour || !cJSON_AddItemToArray(presets,colour)) {cJSON_Delete(colour);goto fail;}
    }
    cJSON *controllers = cJSON_AddArrayToObject(json, "controllers");
    if (controllers == NULL) goto fail;
    for (size_t i = 0; i < profile->controller_count; ++i) {
        const profile_controller_t *controller = &profile->controllers[i];
        cJSON *entry = cJSON_CreateObject();
        if (entry == NULL || !cJSON_AddItemToArray(controllers, entry)) {
            cJSON_Delete(entry);
            goto fail;
        }
        if (!cJSON_AddStringToObject(entry, "mac", controller->mac) ||
            !cJSON_AddStringToObject(entry, "ip", controller->ip) ||
            !cJSON_AddStringToObject(entry, "model", controller->model) ||
            !cJSON_AddStringToObject(entry, "whiteOrder", panel_profile_white_order(profile->white_orders[i]))) goto fail;
    }
    cJSON *groups = cJSON_AddArrayToObject(json, "groups");
    if (!groups) goto fail;
    for (size_t i = 0; i < profile->group_count; ++i) {
        const profile_group_t *group = &profile->groups[i];
        cJSON *entry = cJSON_CreateObject();
        if (!entry || !cJSON_AddItemToArray(groups, entry)) { cJSON_Delete(entry); goto fail; }
        if (!cJSON_AddStringToObject(entry, "id", group->id) ||
            !cJSON_AddStringToObject(entry, "name", group->name)) goto fail;
        cJSON *members = cJSON_AddArrayToObject(entry, "members");
        if (!members) goto fail;
        for (size_t member = 0; member < profile->controller_count; ++member) {
            if (!(group->members & (1u << member))) continue;
            cJSON *mac = cJSON_CreateString(profile->controllers[member].mac);
            if (!mac || !cJSON_AddItemToArray(members, mac)) { cJSON_Delete(mac); goto fail; }
        }
    }
    cJSON *pages = cJSON_AddArrayToObject(json, "pages");
    for (size_t i = 0; pages != NULL && i < profile->page_count; i++) {
        cJSON *page = cJSON_CreateObject();
        if (page == NULL || !cJSON_AddItemToArray(pages, page)) {
            cJSON_Delete(page);
            goto fail;
        }
        if (cJSON_AddStringToObject(page, "id", profile->pages[i].id) == NULL ||
            cJSON_AddStringToObject(page, "name", profile->pages[i].name) == NULL) {
            goto fail;
        }
        cJSON *cues = cJSON_AddArrayToObject(page, "cues");
        if (cues == NULL) {
            goto fail;
        }
        for (size_t j = 0; j < profile->pages[i].cue_count; j++) {
            const profile_cue_t *cue = &profile->pages[i].cues[j];
            cJSON *entry = cJSON_CreateObject();
            if (entry == NULL || !cJSON_AddItemToArray(cues, entry)) {
                cJSON_Delete(entry);
                goto fail;
            }
            if (cJSON_AddStringToObject(entry, "id", cue->id) == NULL ||
                cJSON_AddStringToObject(entry, "label", cue->label) == NULL ||
                cJSON_AddBoolToObject(entry, "visible", cue->visible) == NULL) {
                goto fail;
            }
            const profile_cue_visual_t *visual = &profile->visuals[i * PROFILE_MAX_CUES + j];
            char accent[8];
            snprintf(accent, sizeof(accent), "#%06lX", (unsigned long)visual->accent);
            if (!cJSON_AddBoolToObject(entry, "confirmTouch", !visual->immediate_touch) ||
                !cJSON_AddStringToObject(entry, "icon", panel_profile_icon(visual->icon)) ||
                !cJSON_AddStringToObject(entry, "accent", accent) ||
                !cJSON_AddStringToObject(entry, "accentMode", visual->fixed ? "fixed" : "theme")) goto fail;
            const size_t slot = i * PROFILE_MAX_CUES + j;
            const profile_cue_playback_t *binding = panel_profile_cue_playback(profile, i, j);
            const profile_group_t *group = panel_profile_cue_group(profile, slot);
            if (!add_group_playback(entry, profile, binding, slot)) goto fail;
            if (binding == NULL || group) {
                if (cJSON_AddNullToObject(entry, "playback") == NULL) goto fail;
            } else {
                cJSON *playback = cJSON_AddObjectToObject(entry, "playback");
                if (playback == NULL || cJSON_AddStringToObject(playback, "mac", binding->mac) == NULL ||
                    cJSON_AddStringToObject(playback, "file", binding->file) == NULL ||
                    cJSON_AddBoolToObject(playback, "loop", binding->mode == PROFILE_CUE_FILE_LOOP) == NULL ||
                    cJSON_AddStringToObject(playback, "kind", panel_profile_cue_kind(binding->mode)) == NULL) goto fail;
                if (!add_saved_colour(playback, binding->mode == PROFILE_CUE_COLOUR ? &profile->colours[binding->slot] : NULL)) goto fail;
            }
        }
    }
    if (pages != NULL) {
        return json;
    }
fail:
    cJSON_Delete(json);
    return NULL;
}

static esp_err_t send_json(httpd_req_t *request, cJSON *json)
{
    char *body = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (body == NULL) {
        return respond(request, "500 Internal Server Error", "Response unavailable");
    }
    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    esp_err_t result = httpd_resp_sendstr(request, body);
    cJSON_free(body);
    return result;
}

static bool uint_field(const cJSON *json, const char *key, uint32_t *out)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(json, key);
    if (!cJSON_IsNumber(item) || !(item->valuedouble >= 0 && item->valuedouble <= UINT32_MAX)) {
        return false;
    }
    *out = (uint32_t)item->valuedouble;
    return item->valuedouble == *out;
}

static bool text_field(const cJSON *item, char *text, size_t capacity)
{
    const char *value = cJSON_GetStringValue(item);
    if (value == NULL || strnlen(value, capacity) >= capacity) {
        return false;
    }
    strcpy(text, value);
    return true;
}

static bool parse_colour_precision(const cJSON *json, bool *wide, uint32_t *level)
{
    const cJSON *resolution = cJSON_GetObjectItemCaseSensitive(json, "colorRes");
    const cJSON *dimmer = cJSON_GetObjectItemCaseSensitive(json, "rgbLevel");
    *wide = false; *level = 0;
    if (!resolution && !dimmer) return true;
    const char *name = cJSON_GetStringValue(resolution);
    uint32_t value;
    if (!name || (strcmp(name,"8Bit") && strcmp(name,"16Bit")) || !uint_field(json,"rgbLevel",&value) || value > 65535) return false;
    *wide = !strcmp(name,"16Bit"); *level = panel_rgb_level_encode(value);
    return true;
}

static bool parse_saved_colour(const cJSON *json, profile_cue_colour_t *colour)
{
    uint32_t channels; bool wide;
    memset(colour,0,sizeof(*colour));
    if (!parse_colour_precision(json,&wide,&colour->rgb_level)) return false;
    colour->bits = wide ? 16 : 0;
    const char *mode = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "whiteMode"));
    const cJSON *values = cJSON_GetObjectItemCaseSensitive(json, "values");
    if (!cJSON_IsObject(json) || cJSON_GetArraySize(json) != (cJSON_GetObjectItemCaseSensitive(json,"colorRes") ? 6 : 4) || !uint_field(json, "channels", &channels) ||
        channels < 3 || channels > 5 || !mode || (strcmp(mode, "raw") && strcmp(mode, "warm-cool")) ||
        !text_field(cJSON_GetObjectItemCaseSensitive(json, "pixelType"), colour->pixel_type, sizeof(colour->pixel_type)) ||
        !cJSON_IsArray(values) || cJSON_GetArraySize(values) != channels) return false;
    colour->channels = channels;
    colour->white_mode = !strcmp(mode, "warm-cool") ? PROFILE_COLOUR_WARM_COOL : PROFILE_COLOUR_RAW;
    for (size_t i = 0; i < channels; ++i) {
        const cJSON *value = cJSON_GetArrayItem(values, i);
        if (!cJSON_IsNumber(value) || !(value->valuedouble >= 0 && value->valuedouble <= panel_colour_max(colour->bits)) ||
            value->valuedouble != (unsigned)value->valuedouble) return false;
        colour->values[i] = (uint16_t)value->valuedouble;
    }
    return panel_profile_valid_colour(colour);
}

static bool parse_group_playback(const cJSON *json, panel_profile_t *profile, size_t slot)
{
    const char *group_id = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "group"));
    const char *kind = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "kind"));
    const char *media_type = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "mediaType"));
    const cJSON *loop = cJSON_GetObjectItemCaseSensitive(json, "loop");
    const cJSON *files = cJSON_GetObjectItemCaseSensitive(json, "files");
    const cJSON *colour = cJSON_GetObjectItemCaseSensitive(json, "colour");
    size_t index = 0;
    while (index < profile->group_count && (!group_id || strcmp(group_id, profile->groups[index].id))) ++index;
    if (!cJSON_IsObject(json) || cJSON_GetArraySize(json) != 6 || !kind || !cJSON_IsBool(loop) ||
        index == profile->group_count || profile->playback_count >= PROFILE_MAX_PAGES * PROFILE_MAX_CUES) return false;
    const bool media = !strcmp(kind, "file"), live = !strcmp(kind, "live"), blank = !strcmp(kind, "blank"), coloured = !strcmp(kind, "colour");
    if (!(media || live || blank || coloured) || (!media && cJSON_IsTrue(loop)) ||
        (coloured ? !parse_saved_colour(colour, &profile->colours[slot]) : !cJSON_IsNull(colour))) return false;
    const profile_group_t *group = &profile->groups[index];
    unsigned first = 0;
    while (first < profile->controller_count && !(group->members & (1u << first))) ++first;
    if (first == profile->controller_count) return false;
    if (media) {
        if (!media_type || (strcmp(media_type, "scene") && strcmp(media_type, "playlist")) ||
            !cJSON_IsArray(files) || cJSON_GetArraySize(files) > PROFILE_MAX_CONTROLLERS) return false;
        profile->group_media[slot] = !strcmp(media_type, "playlist");
        uint16_t seen = 0;
        for (int file_index = 0; file_index < cJSON_GetArraySize(files); ++file_index) {
            const cJSON *entry = cJSON_GetArrayItem(files, file_index);
            const char *mac = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "mac"));
            unsigned member = 0;
            while (member < profile->controller_count && (!mac || strcmp(mac, profile->controllers[member].mac))) ++member;
            if (!cJSON_IsObject(entry) || cJSON_GetArraySize(entry) != 2 || member == profile->controller_count ||
                !(group->members & (1u << member)) || (seen & (1u << member)) ||
                !text_field(cJSON_GetObjectItemCaseSensitive(entry, "file"), profile->group_files[slot][member], PIXLITE_MEDIA_NAME_BYTES)) return false;
            const char *file = profile->group_files[slot][member];
            if (file[0] && (!pixlite_valid_media_name(file) || strcmp(strrchr(file, '.'), profile->group_media[slot] ? ".pl" : ".scn"))) return false;
            seen |= 1u << member;
        }
        if (seen != group->members) return false;
    } else if (!cJSON_IsNull(files) || !cJSON_IsNull(cJSON_GetObjectItemCaseSensitive(json, "mediaType"))) return false;
    profile_cue_playback_t *binding = &profile->playback[profile->playback_count++];
    binding->slot = slot;
    binding->mode = media ? (cJSON_IsTrue(loop) ? PROFILE_CUE_FILE_LOOP : PROFILE_CUE_FILE_ONCE) :
        live ? PROFILE_CUE_LIVE : blank ? PROFILE_CUE_BLANK : PROFILE_CUE_COLOUR;
    strcpy(binding->mac, profile->controllers[first].mac);
    if (media) strcpy(binding->file, profile->group_files[slot][first]);
    profile->cue_groups[slot] = index + 1;
    return true;
}

static bool bounded_json(const char *body, size_t length, unsigned maximum_depth)
{
    if (memchr(body, '\0', length) != NULL || strstr(body, "\\u0000") != NULL) {
        return false;
    }
    unsigned depth = 0;
    bool quoted = false;
    for (size_t i = 0; i < length; i++) {
        const char byte = body[i];
        if (quoted && byte == '\\') {
            ++i;
        } else if (byte == '"') {
            quoted = !quoted;
        } else if (!quoted && (byte == '[' || byte == '{')) {
            if (++depth > maximum_depth) return false;
        } else if (!quoted && (byte == ']' || byte == '}')) {
            if (depth == 0) return false;
            --depth;
        }
    }
    return depth == 0 && !quoted;
}

static bool parse_profile(const char *body, size_t length, panel_profile_t *profile)
{
    /* A new document replaces the parse result, including binding counters. */
    memset(profile, 0, sizeof(*profile));
    if (!bounded_json(body, length, 8)) return false;
    cJSON *json = cJSON_ParseWithLengthOpts(body, length + 1, NULL, true);
    const cJSON *pages = cJSON_GetObjectItemCaseSensitive(json, "pages");
    const cJSON *controllers = cJSON_GetObjectItemCaseSensitive(json, "controllers");
    int controller_count = cJSON_GetArraySize(controllers);
    const cJSON *wake_enabled = cJSON_GetObjectItemCaseSensitive(json, "wakeEnabled");
    const cJSON *power_enabled = cJSON_GetObjectItemCaseSensitive(json, "powerPageEnabled");
    const cJSON *colour_enabled = cJSON_GetObjectItemCaseSensitive(json, "colourPageEnabled");
    int page_count = cJSON_GetArraySize(pages);
    bool valid = cJSON_IsObject(json) && cJSON_GetArraySize(json) == 15 &&
        uint_field(json, "schemaVersion", &profile->schema_version) &&
        profile->schema_version == PROFILE_SCHEMA_VERSION &&
        uint_field(json, "revision", &profile->revision) &&
        uint_field(json, "homePage", &profile->home_page) &&
        uint_field(json, "brightness", &profile->brightness) &&
        uint_field(json, "idleMinutes", &profile->idle_minutes) &&
        cJSON_IsBool(wake_enabled) &&
        cJSON_IsBool(power_enabled) &&
        cJSON_IsBool(colour_enabled) &&
        text_field(cJSON_GetObjectItemCaseSensitive(json, "wakeTitle"), profile->wake_title, sizeof(profile->wake_title)) &&
        cJSON_IsArray(pages) && page_count >= 1 && page_count <= PROFILE_MAX_PAGES &&
        cJSON_IsArray(controllers) && controller_count <= PROFILE_MAX_CONTROLLERS;
    profile->wake_enabled = cJSON_IsTrue(wake_enabled);
    profile->power_page_enabled = cJSON_IsTrue(power_enabled);
    profile->colour_page_enabled = cJSON_IsTrue(colour_enabled);
    const char *accent = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json,"interfaceAccent"));
    valid = valid && accent && strlen(accent)==7 && accent[0]=='#' && strspn(accent+1,"0123456789abcdefABCDEF")==6;
    if (valid) {const uint32_t rgb=strtoul(accent+1,NULL,16);profile->interface_accent=rgb==0xF15A2C?0:rgb+1;}
    const char *language=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json,"language"));
    valid=valid&&language&&(!strcmp(language,"en-US")||!strcmp(language,"fr")||!strcmp(language,"es"));
    if(valid)profile->language=!strcmp(language,"fr")?1:!strcmp(language,"es")?2:0;
    const cJSON *presets = cJSON_GetObjectItemCaseSensitive(json,"colourPresets");
    valid = valid && cJSON_IsArray(presets) && cJSON_GetArraySize(presets)==3;
    for (unsigned i=0;valid && i<3;++i) {
        const char *hex=cJSON_GetStringValue(cJSON_GetArrayItem(presets,i));
        valid=hex && strlen(hex)==7 && hex[0]=='#' && strspn(hex+1,"0123456789abcdefABCDEF")==6;
        if(valid){const uint32_t rgb=strtoul(hex+1,NULL,16);profile->colour_presets[i]=0;
            if(rgb!=panel_profile_colour_preset(profile,i))profile->colour_presets[i]=rgb+1;}
    }
    if (valid) profile->page_count = page_count;
    if (valid) profile->controller_count = controller_count;
    for (size_t i = 0; valid && i < profile->controller_count; ++i) {
        const cJSON *entry = cJSON_GetArrayItem(controllers, i);
        profile_controller_t *controller = &profile->controllers[i];
        const char *order = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "whiteOrder"));
        unsigned role = PROFILE_WHITE_UNASSIGNED;
        while (role <= PROFILE_WHITE_COOL_WARM && (!order || strcmp(order, panel_profile_white_order(role)))) ++role;
        profile->white_orders[i] = role;
        valid = role <= PROFILE_WHITE_COOL_WARM && cJSON_IsObject(entry) && cJSON_GetArraySize(entry) == 4 &&
            text_field(cJSON_GetObjectItemCaseSensitive(entry, "mac"), controller->mac, sizeof(controller->mac)) &&
            text_field(cJSON_GetObjectItemCaseSensitive(entry, "ip"), controller->ip, sizeof(controller->ip)) &&
            text_field(cJSON_GetObjectItemCaseSensitive(entry, "model"), controller->model, sizeof(controller->model));
    }
    const cJSON *groups = cJSON_GetObjectItemCaseSensitive(json, "groups");
    const int group_count = cJSON_GetArraySize(groups);
    valid = valid && cJSON_IsArray(groups) && group_count <= PROFILE_MAX_GROUPS;
    profile->group_count = valid ? (unsigned)group_count : 0;
    memset(profile->groups, 0, sizeof(profile->groups));
    for (size_t i = 0; valid && i < profile->group_count; ++i) {
        const cJSON *entry = cJSON_GetArrayItem(groups, i);
        const cJSON *members = cJSON_GetObjectItemCaseSensitive(entry, "members");
        const int count = cJSON_GetArraySize(members);
        profile_group_t *group = &profile->groups[i];
        valid = cJSON_IsObject(entry) && cJSON_GetArraySize(entry) == 3 &&
            text_field(cJSON_GetObjectItemCaseSensitive(entry, "id"), group->id, sizeof(group->id)) &&
            strspn(group->id, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == strlen(group->id) &&
            text_field(cJSON_GetObjectItemCaseSensitive(entry, "name"), group->name, sizeof(group->name)) &&
            panel_profile_valid_label(group->name, sizeof(group->name)) &&
            cJSON_IsArray(members) && count > 0 && count <= PROFILE_MAX_CONTROLLERS;
        for (size_t previous = 0; valid && previous < i; ++previous)
            if (!strcmp(group->id, profile->groups[previous].id)) valid = false;
        for (int member = 0; valid && member < count; ++member) {
            const char *mac = cJSON_GetStringValue(cJSON_GetArrayItem(members, member));
            size_t index = 0;
            while (index < profile->controller_count && (!mac || strcmp(mac, profile->controllers[index].mac))) ++index;
            if (index == profile->controller_count || (group->members & (1u << index))) valid = false;
            else group->members |= 1u << index;
        }
    }
    for (size_t i = 0; valid && i < profile->page_count; i++) {
        const cJSON *page = cJSON_GetArrayItem(pages, i);
        const cJSON *cues = cJSON_GetObjectItemCaseSensitive(page, "cues");
        int count = cJSON_GetArraySize(cues);
        profile_page_t *target = &profile->pages[i];
        valid = cJSON_IsObject(page) && cJSON_GetArraySize(page) == 3 &&
            text_field(cJSON_GetObjectItemCaseSensitive(page, "id"), target->id, sizeof(target->id)) &&
            text_field(cJSON_GetObjectItemCaseSensitive(page, "name"), target->name, sizeof(target->name)) &&
            cJSON_IsArray(cues) && count <= PROFILE_MAX_CUES;
        if (valid) target->cue_count = count;
        for (size_t j = 0; valid && j < target->cue_count; j++) {
            const cJSON *entry = cJSON_GetArrayItem(cues, j);
            const cJSON *visible = cJSON_GetObjectItemCaseSensitive(entry, "visible");
            profile_cue_t *cue = &target->cues[j];
            const cJSON *playback = cJSON_GetObjectItemCaseSensitive(entry, "playback");
            const char *icon = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "icon"));
            const char *accent = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "accent"));
            const char *mode = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "accentMode"));
            profile_cue_visual_t *visual = &profile->visuals[i * PROFILE_MAX_CUES + j];
            while (panel_profile_icon(visual->icon) && (!icon || strcmp(icon, panel_profile_icon(visual->icon)))) ++visual->icon;
            const cJSON *confirm = cJSON_GetObjectItemCaseSensitive(entry, "confirmTouch");
            valid = cJSON_IsObject(entry) && cJSON_GetArraySize(entry) == 9 && cJSON_IsBool(confirm) &&
                panel_profile_icon(visual->icon) &&
                accent && strlen(accent) == 7 && accent[0] == '#' && strspn(accent + 1, "0123456789ABCDEFabcdef") == 6 &&
                mode && (!strcmp(mode, "theme") || !strcmp(mode, "fixed")) &&
                text_field(cJSON_GetObjectItemCaseSensitive(entry, "id"), cue->id, sizeof(cue->id)) &&
                text_field(cJSON_GetObjectItemCaseSensitive(entry, "label"), cue->label, sizeof(cue->label)) &&
                cJSON_IsBool(visible);
            if (valid) {
                visual->accent = strtoul(accent + 1, NULL, 16);
                visual->fixed = !strcmp(mode, "fixed");
                visual->immediate_touch = cJSON_IsFalse(confirm);
            }
            cue->visible = cJSON_IsTrue(visible);
            const cJSON *group_playback = cJSON_GetObjectItemCaseSensitive(entry, "groupPlayback");
            if (valid && !cJSON_IsNull(group_playback)) {
                valid = cJSON_IsNull(playback) && parse_group_playback(group_playback, profile, i * PROFILE_MAX_CUES + j);
            } else if (valid && !cJSON_IsNull(playback)) {
                profile_cue_playback_t *binding = &profile->playback[profile->playback_count];
                const cJSON *loop = cJSON_GetObjectItemCaseSensitive(playback, "loop");
                const char *kind = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(playback, "kind"));
                const char *file = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(playback, "file"));
                const bool media = kind && !strcmp(kind, "file");
                const bool live = kind && !strcmp(kind, "live");
                const bool blank = kind && !strcmp(kind, "blank");
                const bool coloured = kind && !strcmp(kind, "colour");
                const cJSON *colour = cJSON_GetObjectItemCaseSensitive(playback, "colour");
                valid = cJSON_IsObject(playback) && cJSON_GetArraySize(playback) == 5 && cJSON_IsBool(loop) &&
                    text_field(cJSON_GetObjectItemCaseSensitive(playback, "mac"), binding->mac, sizeof(binding->mac)) &&
                    (media ? text_field(cJSON_GetObjectItemCaseSensitive(playback, "file"), binding->file, sizeof(binding->file)) :
                     ((live || blank || coloured) && file && !file[0] && !cJSON_IsTrue(loop))) &&
                    (coloured ? parse_saved_colour(colour, &profile->colours[i * PROFILE_MAX_CUES + j]) : cJSON_IsNull(colour));
                if (valid) {
                    binding->slot = i * PROFILE_MAX_CUES + j;
                    binding->mode = media ? (cJSON_IsTrue(loop) ? PROFILE_CUE_FILE_LOOP : PROFILE_CUE_FILE_ONCE) :
                        live ? PROFILE_CUE_LIVE : blank ? PROFILE_CUE_BLANK : PROFILE_CUE_COLOUR;
                    profile->playback_count++;
                }
            }
        }
    }
    cJSON_Delete(json);
    return valid;
}

static esp_err_t read_profile(httpd_req_t *request)
{
    const char *error = auth_error(request, NULL);
    if (error != NULL) {
        return respond(request, error, "Enter the code shown on the panel");
    }
    panel_profile_t *profile = panel_memory_allocate(sizeof(*profile));
    if (profile == NULL) return respond(request, "500 Internal Server Error", "Profile unavailable");
    panel_profile_snapshot(profile);
    cJSON *json = profile_json(profile);
    free(profile);
    httpd_resp_set_hdr(request, "X-Advatek-Services", "1");
#ifdef ESP_PLATFORM
    httpd_resp_set_hdr(request, "X-Advatek-Screensaver", "1");
    httpd_resp_set_hdr(request, "X-Advatek-Osc", "1");
    // The authenticated workspace can identify this build even when the
    // optional OTA handlers are absent. ADAR keeps its Assistant identity.
#ifdef ADVATEK_OTA_RELEASE
    char build[64];
    snprintf(build, sizeof(build), "%s (%lu)", PIXLITE_GATEWAY_VERSION PIXLITE_GATEWAY_RELEASE_SUFFIX,
             (unsigned long)ADVATEK_OTA_RELEASE);
    httpd_resp_set_hdr(request, "X-Advatek-Build", build);
#else
    httpd_resp_set_hdr(request, "X-Advatek-Build", PIXLITE_GATEWAY_VERSION PIXLITE_GATEWAY_RELEASE_SUFFIX);
#endif
#endif
    return send_json(request, json);
}

static esp_err_t store_profile(void *context)
{
    return panel_profile_save(context);
}

static esp_err_t read_last_action(httpd_req_t *request)
{
    if (!header_equals(request, "X-Advatek-Profile", "1")) {
        return respond(request, "403 Forbidden", "Use the panel workspace");
    }
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error) return respond(request, error, "Sign in to view the last action");
    const uint32_t revision = panel_profile_revision();
    panel_last_action_t snapshot;
    const bool present = panel_read_last_action(revision, generation, &snapshot);
    cJSON *json = present ? cJSON_CreateObject() : cJSON_CreateNull();
    if (!json || (present && (!cJSON_AddStringToObject(json, "outcome", snapshot.message) ||
        !cJSON_AddStringToObject(json, "action", panel_last_action_label(&snapshot)) ||
        !cJSON_AddStringToObject(json, "model", snapshot.controller.model) ||
        !cJSON_AddStringToObject(json, "address", snapshot.controller.ip) ||
        !cJSON_AddStringToObject(json, "file", snapshot.binding.file)))) {
        cJSON_Delete(json);
        return respond(request, "503 Service Unavailable", "Last action unavailable");
    }
    if (present && snapshot.group_count) {
        if (snapshot.group_count > PROFILE_MAX_CONTROLLERS || !cJSON_AddStringToObject(json,"group",snapshot.group_name)) goto action_fail;
        cJSON *members = cJSON_AddArrayToObject(json,"members");
        if (!members) goto action_fail;
        for (unsigned index=0; index<snapshot.group_count; ++index) {
            const panel_group_member_t *member = &snapshot.members[index];
            cJSON *entry = cJSON_CreateObject();
            if (!entry || !cJSON_AddItemToArray(members,entry)) {cJSON_Delete(entry); goto action_fail;}
            if (!cJSON_AddStringToObject(entry,"mac",member->controller.mac) ||
                !cJSON_AddStringToObject(entry,"model",member->controller.model) ||
                !cJSON_AddStringToObject(entry,"address",member->controller.ip) ||
                !panel_member_action(member) || !cJSON_AddStringToObject(entry,"action",panel_member_action(member)) ||
                !cJSON_AddStringToObject(entry,"file",member->binding.file) ||
                !cJSON_AddStringToObject(entry,"outcome",panel_group_result_label(member->result))) goto action_fail;
        }
    }
    if (revision != panel_profile_revision() || generation != profile_auth_generation()) {
        cJSON_Delete(json);
        return respond(request, "409 Conflict", "Panel settings or credentials changed");
    }
    return send_json(request, json);
action_fail:
    cJSON_Delete(json);
    return respond(request,"503 Service Unavailable","Group results unavailable");
}

static esp_err_t read_observations(httpd_req_t *request)
{
    if (!header_equals(request, "X-Advatek-Profile", "1") || request->content_len) {
        return respond(request, "403 Forbidden", "Use the panel workspace");
    }
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error) return respond(request, error, "Sign in to view panel observations");
    const uint32_t revision = panel_profile_revision();
    panel_observer_snapshot_t snapshot;
    if (!panel_read_observations(revision, generation, &snapshot) || snapshot.count > PROFILE_MAX_CONTROLLERS) {
        return respond(request, "503 Service Unavailable", "Panel observations unavailable");
    }
    cJSON *json = cJSON_CreateObject();
    cJSON *controllers = json ? cJSON_AddArrayToObject(json, "controllers") : NULL;
    cJSON *missing = json ? cJSON_AddArrayToObject(json, "missingCueSlots") : NULL;
    if (!controllers || !missing || !cJSON_AddNumberToObject(json, "revision", revision) ||
        !cJSON_AddBoolToObject(json, "demo", panel_demo_enabled())) goto failed;
    for (size_t i = 0; i < snapshot.count; ++i) {
        cJSON *entry = cJSON_CreateObject();
        if (!entry || !cJSON_AddItemToArray(controllers, entry)) { cJSON_Delete(entry); goto failed; }
        if (!cJSON_AddStringToObject(entry, "mac", snapshot.controllers[i].mac) ||
            !cJSON_AddStringToObject(entry, "phase", panel_connection_name(snapshot.controllers[i].phase)) ||
            !cJSON_AddBoolToObject(entry, "blocked", snapshot.controllers[i].blocked)) goto failed;
    }
    cJSON *playing = snapshot.playing_slots ? cJSON_AddArrayToObject(json, "playing") : NULL;
    if (snapshot.playing_slots && !playing) goto failed;
    for (size_t slot = 0; slot < sizeof(snapshot.missing_cues) / sizeof(snapshot.missing_cues[0]); ++slot) {
        if (snapshot.playing_slots & (UINT64_C(1) << slot)) {
            cJSON *number = cJSON_CreateNumber(slot);
            if (!number || !cJSON_AddItemToArray(playing, number)) { cJSON_Delete(number); goto failed; }
        }
        if (snapshot.missing_cues[slot]) {
            cJSON *number = cJSON_CreateNumber(slot);
            if (!number || !cJSON_AddItemToArray(missing, number)) { cJSON_Delete(number); goto failed; }
        }
    }
    if (revision != panel_profile_revision() || generation != profile_auth_generation()) {
        cJSON_Delete(json);
        return respond(request, "409 Conflict", "Panel settings or credentials changed");
    }
    return send_json(request, json);
failed:
    cJSON_Delete(json);
    return respond(request, "503 Service Unavailable", "Panel observations unavailable");
}

static const char *ethernet_phase(panel_ethernet_report_t phase)
{
    switch (phase) {
    case PANEL_ETHERNET_CHANGING: return "changing";
    case PANEL_ETHERNET_TRIAL: return "trial";
    case PANEL_ETHERNET_RESTORE_REQUIRED: return "restore-required";
    case PANEL_ETHERNET_STORAGE_UNKNOWN: return "storage-unknown";
    default: return "idle";
    }
}

static bool add_saved_ipv4(cJSON *json, const char *name, uint32_t value)
{
    if (!value) return cJSON_AddNullToObject(json, name) != NULL;
    char text[16];
    snprintf(text, sizeof(text), "%u.%u.%u.%u", (unsigned)(value >> 24), (unsigned)(value >> 16 & 255),
             (unsigned)(value >> 8 & 255), (unsigned)(value & 255));
    return cJSON_AddStringToObject(json, name, text) != NULL;
}

static cJSON *saved_ethernet(panel_ethernet_report_t phase)
{
    panel_network_settings_t settings;
    if (phase == PANEL_ETHERNET_CHANGING || phase == PANEL_ETHERNET_STORAGE_UNKNOWN ||
        panel_network_load(&settings) != ESP_OK) return cJSON_CreateNull();
    cJSON *saved = cJSON_CreateObject();
    if (!saved || !cJSON_AddStringToObject(saved, "mode", settings.automatic ? "automatic" : "static") ||
        !add_saved_ipv4(saved, "ipv4", settings.address) || !add_saved_ipv4(saved, "netmask", settings.mask) ||
        !add_saved_ipv4(saved, "gateway", settings.gateway) || !add_saved_ipv4(saved, "dns", settings.dns)) {
        cJSON_Delete(saved);
        return NULL;
    }
    return saved;
}

static esp_err_t read_network(httpd_req_t *request)
{
    if (!header_equals(request, "X-Advatek-Profile", "1")) {
        return respond(request, "403 Forbidden", "Use the panel workspace");
    }
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error != NULL) return respond(request, error, "Sign in to read the Ethernet connection");
    const panel_ethernet_observation_t observation = panel_ethernet_observe();
    const uint32_t profile_revision = panel_profile_revision();
    const profile_identity_t *identity = profile_identity_get();
    esp_netif_t *interface = esp_netif_get_handle_from_ifkey("ETH_DEF");
    bool linked = interface && board_ethernet_ch390_link_up();
    esp_netif_ip_info_t address = {0};
    const bool observed = linked && esp_netif_get_ip_info(interface, &address) == ESP_OK && address.ip.addr != 0;
    esp_netif_dhcp_status_t dhcp;
    const char *active_mode = NULL;
    if (observed && esp_netif_dhcpc_get_status(interface, &dhcp) == ESP_OK) {
        if (dhcp == ESP_NETIF_DHCP_STARTED) active_mode = "automatic";
        else if (dhcp == ESP_NETIF_DHCP_STOPPED) active_mode = "static";
    }
    linked = linked && board_ethernet_ch390_link_up();
    const bool has_address = observed && linked;
    char ip[16], mask[16], gateway[16], origin[24];
    if (has_address) {
        snprintf(ip, sizeof(ip), IPSTR, IP2STR(&address.ip));
        snprintf(mask, sizeof(mask), IPSTR, IP2STR(&address.netmask));
        snprintf(gateway, sizeof(gateway), IPSTR, IP2STR(&address.gw));
        snprintf(origin, sizeof(origin), "https://%s", ip);
    }
    cJSON *json = cJSON_CreateObject();
    if (!json || !cJSON_AddStringToObject(json, "link", !interface ? "unavailable" : linked ? "up" : "down") ||
        !(has_address ? cJSON_AddStringToObject(json, "ipv4", ip) : cJSON_AddNullToObject(json, "ipv4")) ||
        !(has_address ? cJSON_AddStringToObject(json, "netmask", mask) : cJSON_AddNullToObject(json, "netmask")) ||
        !(has_address && address.gw.addr ? cJSON_AddStringToObject(json, "gateway", gateway) : cJSON_AddNullToObject(json, "gateway")) ||
        !(has_address && identity ? cJSON_AddBoolToObject(json, "matchesHttpsOrigin", strcmp(origin, identity->origin) == 0) :
            cJSON_AddNullToObject(json, "matchesHttpsOrigin")) ||
        !(has_address && active_mode ? cJSON_AddStringToObject(json, "activeMode", active_mode) :
                                      cJSON_AddNullToObject(json, "activeMode")) ||
        !cJSON_AddStringToObject(json, "phase", ethernet_phase(observation.phase))) {
        cJSON_Delete(json);
        return respond(request, "503 Service Unavailable", "Ethernet status unavailable");
    }
    if (!cJSON_AddBoolToObject(json, "editable", panel_network_web_available()) ||
        !cJSON_AddNumberToObject(json, "profileRevision", profile_revision) ||
        !cJSON_AddBoolToObject(json, "adarControl", adar_control_supported())) {
        cJSON_Delete(json);
        return respond(request, "503 Service Unavailable", "Ethernet status unavailable");
    }
    cJSON *saved = saved_ethernet(observation.phase);
    if (!saved || !cJSON_AddItemToObject(json, "saved", saved)) {
        cJSON_Delete(saved);
        cJSON_Delete(json);
        return respond(request, "503 Service Unavailable", "Ethernet status unavailable");
    }
    if (!cJSON_AddBoolToObject(json, "clockReady", pixlite_clock_ready())) {
        cJSON_Delete(json);
        return respond(request, "503 Service Unavailable", "Ethernet status unavailable");
    }
    if (generation != profile_auth_generation() || profile_revision != panel_profile_revision() ||
        observation.version != panel_ethernet_observe().version) {
        cJSON_Delete(json);
        return respond(request, "409 Conflict", "Ethernet settings or credentials changed. Read again.");
    }
    return send_json(request, json);
}

enum { PROFILE_WEB_BODY_BYTES = 131072 };

static esp_err_t write_profile(httpd_req_t *request)
{
    if (!trusted_origin(request) ||
        !header_equals(request, "X-Advatek-Profile", "1")) {
        return respond(request, "403 Forbidden", "Use the panel profile editor");
    }
    unsigned generation = 0;
    const char *error = auth_error(request, &generation);
    if (error != NULL) {
        return respond(request, error, "Enter the code shown on the panel");
    }
    if (!header_equals(request, "Content-Type", "application/json")) {
        return respond(request, "415 Unsupported Media Type", "Expected JSON profile");
    }
    if (request->content_len == 0 || request->content_len > PROFILE_WEB_BODY_BYTES) {
        return respond(request, "413 Payload Too Large", "Invalid profile size");
    }
    const int64_t deadline = esp_timer_get_time() + 10000000;
    char *body = panel_memory_allocate(request->content_len + 1);
    if (body == NULL) {
        return respond(request, "500 Internal Server Error", "Profile receive unavailable");
    }
    size_t received = 0;
    while (received < request->content_len) {
        if (esp_timer_get_time() >= deadline) { free(body); return respond(request, "408 Request Timeout", "Profile receive expired"); }
        int result = httpd_req_recv(request, body + received, request->content_len - received);
        if (result <= 0) {
            free(body);
            return ESP_FAIL;
        }
        received += result;
    }
    if (esp_timer_get_time() >= deadline) { free(body); return respond(request, "408 Request Timeout", "Profile receive expired"); }
    body[received] = '\0';
    panel_profile_t *profile = panel_memory_allocate(sizeof(*profile));
    bool valid = profile != NULL && parse_profile(body, received, profile);
    free(body);
    if (profile == NULL) return respond(request, "500 Internal Server Error", "Profile unavailable");
    if (esp_timer_get_time() >= deadline) { free(profile); return respond(request, "408 Request Timeout", "Profile receive expired"); }
    const esp_err_t result = valid ? profile_auth_apply(generation, store_profile, profile) : ESP_ERR_INVALID_ARG;
    cJSON *json = result == ESP_OK ? profile_json(profile) : NULL;
    free(profile);
    if (result == ESP_ERR_INVALID_VERSION) {
        return respond(request, "409 Conflict", "Profile changed. Reload before saving.");
    }
    if (result == ESP_ERR_INVALID_STATE && generation != profile_auth_generation()) {
        return respond(request, "409 Conflict", "Administrator credentials changed. Sign in again.");
    }
    if (result == ESP_ERR_INVALID_ARG) {
        return respond(request, "400 Bad Request", "Invalid panel profile");
    }
    if (result == ESP_ERR_NOT_SUPPORTED) {
        return respond(request, "412 Precondition Failed", "Install compatible recovery firmware before saving new profile features.");
    }
    if (result != ESP_OK) {
        return respond(request, "500 Internal Server Error", "Profile could not be stored");
    }
    return send_json(request, json);
}

static esp_err_t serve_editor(httpd_req_t *request)
{
    const char *content = request->user_ctx;
    bool script = content == profile_js;
    httpd_resp_set_type(request, script ? "text/javascript; charset=utf-8" : "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");
    return httpd_resp_sendstr(request, content);
}

static esp_err_t discover_controllers(httpd_req_t *request)
{
    if (!trusted_origin(request) ||
        !header_equals(request, "X-Advatek-Profile", "1")) {
        return respond(request, "403 Forbidden", "Use the panel workspace");
    }
    const char *error = auth_error(request, NULL);
    if (error != NULL) return respond(request, error, "Enter the code shown on the panel");
    if (request->content_len != 0) return respond(request, "400 Bad Request", "Discovery takes no body");
    cJSON *devices = NULL;
    if (adar_discover_pixlites(&devices) != ESP_OK) {
        return respond(request, "503 Service Unavailable", "Wired discovery unavailable");
    }
    return send_json(request, devices);
}

static esp_err_t change_passcode(httpd_req_t *request)
{
    if (!trusted_origin(request) ||
        !header_equals(request, "X-Advatek-Profile", "1")) {
        return respond(request, "403 Forbidden", "Use the panel workspace");
    }
    unsigned generation = 0;
    const char *error = auth_error(request, &generation);
    if (error != NULL) return respond(request, error, "Sign in to change the passcode");
    if (!header_equals(request, "Content-Type", "text/plain") || request->content_len < 6 ||
        request->content_len > 8) return respond(request, "400 Bad Request", "Use six to eight digits");
    char code[8] = {0};
    size_t received = 0;
    while (received < request->content_len) {
        const int count = httpd_req_recv(request, code + received, request->content_len - received);
        if (count <= 0) {
            mbedtls_platform_zeroize(code, sizeof(code));
            return ESP_FAIL;
        }
        received += count;
    }
    const esp_err_t result = profile_auth_change(generation, code, received);
    mbedtls_platform_zeroize(code, sizeof(code));
    if (result == ESP_ERR_INVALID_ARG) return respond(request, "400 Bad Request", "Choose a different code of six to eight digits");
    if (result == ESP_ERR_INVALID_STATE) return respond(request, "409 Conflict", "Administrator credentials changed. Sign in again.");
    if (result != ESP_OK) return respond(request, "500 Internal Server Error", "Passcode could not be stored");
    return respond(request, "204 No Content", "");
}

static bool add_controller_status(cJSON *response, const pixlite_status_t *status)
{
    if (status->mode == NULL) return cJSON_AddNullToObject(response, "status") != NULL;
    cJSON *object = cJSON_AddObjectToObject(response, "status");
    return object != NULL && cJSON_AddStringToObject(object, "mode", status->mode) &&
        (!status->operation || cJSON_AddStringToObject(object, "operation", status->operation)) &&
        (!status->file[0] || cJSON_AddStringToObject(object, "file", status->file)) &&
        (!status->playlist_item[0] || cJSON_AddStringToObject(object, "playlistItem", status->playlist_item)) &&
        (!status->has_count || cJSON_AddNumberToObject(object, "count", status->count)) &&
        (!status->has_pause || cJSON_AddBoolToObject(object, "paused", status->paused)) &&
        (!status->has_error || cJSON_AddNumberToObject(object, "errorCode", status->error_code));
}

typedef struct {
    uint32_t revision;
    unsigned generation;
    int64_t deadline;
} controller_authority_t;

static bool add_controller_ports(cJSON *object, const pixlite_statistics_t *stats)
{
    if (!stats->port_count) return true;
    cJSON *ports = cJSON_AddArrayToObject(object, "ports");
    if (ports == NULL) return false;
    for (size_t i = 0; i < stats->port_count; ++i) {
        const pixlite_port_statistics_t *port = &stats->ports[i];
        cJSON *entry = cJSON_CreateObject();
        if (entry == NULL || !cJSON_AddItemToArray(ports, entry)) {
            cJSON_Delete(entry);
            return false;
        }
        if ((port->has_link && !cJSON_AddBoolToObject(entry, "up", port->link_up)) ||
            (port->speed && !cJSON_AddNumberToObject(entry, "speed", port->speed)) ||
            (port->has_duplex && !cJSON_AddBoolToObject(entry, "fullDuplex", port->full_duplex))) return false;
    }
    return true;
}

static bool add_controller_intensity(cJSON *response, const pixlite_inspection_t *inspection)
{
    if (!inspection->intensity_read) return cJSON_AddNullToObject(response, "intensity") != NULL;
    cJSON *outputs = cJSON_AddArrayToObject(response, "intensity");
    if (!outputs) return false;
    for (unsigned i = 0; i < PIXLITE_INTENSITY_OUTPUTS; ++i) {
        const pixlite_intensity_output_t *output = &inspection->intensity.outputs[i];
        if (!output->present) continue;
        cJSON *item = cJSON_CreateObject();
        if (!item || !cJSON_AddNumberToObject(item, "output", i) ||
            !cJSON_AddBoolToObject(item, "highPriority", output->high_priority) ||
            !cJSON_AddNumberToObject(item, "liveFactor", output->live_factor) ||
            !cJSON_AddNumberToObject(item, "programmedFactor", output->programmed_factor) ||
            !cJSON_AddItemToArray(outputs, item)) {
            cJSON_Delete(item);
            return false;
        }
    }
    return true;
}

static bool add_power_reading(cJSON *object, const char *name, pixlite_power_reading_t reading)
{
    return reading.known ? cJSON_AddNumberToObject(object, name, reading.value) != NULL :
        cJSON_AddNullToObject(object, name) != NULL;
}

static bool add_controller_power(cJSON *response, const pixlite_inspection_t *inspection)
{
    if (!inspection->power_read) return cJSON_AddNullToObject(response, "power") != NULL;
    const pixlite_power_t *power = &inspection->power;
    cJSON *object = cJSON_AddObjectToObject(response, "power");
    if (!object || !cJSON_AddBoolToObject(object, "electronicFuse", power->capability.electronic_fuse) ||
        !cJSON_AddBoolToObject(object, "portVoltage", power->capability.port_voltage)) return false;
    cJSON *banks = cJSON_AddArrayToObject(object, "banksMillivolts");
    cJSON *ports = cJSON_AddArrayToObject(object, "ports");
    if (!banks || !ports) return false;
    for (unsigned i = 0; i < power->capability.banks; ++i) {
        const pixlite_power_reading_t reading = power->bank_mv[i];
        cJSON *entry = reading.known ? cJSON_CreateNumber(reading.value) : cJSON_CreateNull();
        if (!entry || !cJSON_AddItemToArray(banks, entry)) {
            cJSON_Delete(entry);
            return false;
        }
    }
    static const char *const states[] = {"unknown", "active", "inactive", "overcurrent", "blown", "no-bank-power"};
    for (unsigned i = 0; i < power->capability.ports; ++i) {
        const pixlite_power_port_t *port = &power->ports[i];
        cJSON *entry = cJSON_CreateObject();
        if (!entry || !add_power_reading(entry, "currentMilliamps", port->current_ma) ||
            !add_power_reading(entry, "voltageMillivolts", port->voltage_mv) ||
            !cJSON_AddStringToObject(entry, "fuse", states[port->fuse]) ||
            !cJSON_AddItemToArray(ports, entry)) {
            cJSON_Delete(entry);
            return false;
        }
    }
    return true;
}

static bool add_controller_statistics(cJSON *response, const pixlite_statistics_t *stats)
{
    if (!stats->address[0] && !stats->netmask[0] && !stats->gateway[0] &&
        !stats->has_temperature && !stats->has_cpu && !stats->port_count) {
        return cJSON_AddNullToObject(response, "statistics") != NULL;
    }
    cJSON *object = cJSON_AddObjectToObject(response, "statistics");
    return object != NULL &&
        (!stats->address[0] || cJSON_AddStringToObject(object, "address", stats->address)) &&
        (!stats->netmask[0] || cJSON_AddStringToObject(object, "netmask", stats->netmask)) &&
        (!stats->gateway[0] || cJSON_AddStringToObject(object, "gateway", stats->gateway)) &&
        (!stats->has_temperature || cJSON_AddNumberToObject(object, "temperature", stats->temperature)) &&
        (!stats->has_cpu || cJSON_AddNumberToObject(object, "cpu", stats->cpu)) &&
        add_controller_ports(object, stats);
}

static bool controller_authorized(void *context)
{
    const controller_authority_t *authority = context;
    return profile_auth_generation() == authority->generation && panel_profile_revision() == authority->revision &&
        esp_timer_get_time() < authority->deadline;
}

#ifdef ADVATEK_OTA_WEB_BENCH
enum { OTA_UPLOAD_US = 120000000, OTA_STAGE_US = 300000000, OTA_ACTIVATE_US = 30000000 };

/* Only the synchronous HTTP server task accesses this record. */
static struct {
    ota_slot_image_t image;
    controller_authority_t authority;
    char token[33];
} firmware_pending;

static void discard_firmware_stage(void)
{
    ota_slot_discard(&firmware_pending.image);
    memset(&firmware_pending, 0, sizeof(firmware_pending));
}

static void expire_firmware_stage(void)
{
    if (firmware_pending.image.size && !controller_authorized(&firmware_pending.authority)) {
        discard_firmware_stage();
    }
}

typedef struct {
    httpd_req_t *request;
    controller_authority_t authority;
} firmware_upload_t;

static bool firmware_upload_authorized(void *context)
{
    firmware_upload_t *upload = context;
    return controller_authorized(&upload->authority);
}

static int receive_firmware(void *context, uint8_t *bytes, size_t capacity)
{
    firmware_upload_t *upload = context;
    return httpd_req_recv(upload->request, (char *)bytes, capacity);
}

static esp_err_t refuse_firmware_upload(httpd_req_t *request, const char *status, const char *message)
{
    httpd_resp_set_hdr(request, "Connection", "close");
    respond(request, status, message);
    /* Close instead of draining a body that failed admission or expired. */
    return ESP_FAIL;
}

static bool firmware_origin(httpd_req_t *request)
{
    return trusted_origin(request) && header_equals(request, "X-Advatek-Profile", "1");
}

static bool add_firmware_slot(cJSON *body, const char *key, const esp_partition_t *partition)
{
    if (partition != NULL && partition->type == ESP_PARTITION_TYPE_APP) {
        if (partition->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_0) {
            return cJSON_AddStringToObject(body, key, "ota_0") != NULL;
        }
        if (partition->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_1) {
            return cJSON_AddStringToObject(body, key, "ota_1") != NULL;
        }
    }
    return cJSON_AddNullToObject(body, key) != NULL;
}

static esp_err_t read_firmware_status(httpd_req_t *request)
{
    if (!header_equals(request, "X-Advatek-Profile", "1")) {
        return respond(request, "403 Forbidden", "Use the panel workspace");
    }
    const char *error = auth_error(request, NULL);
    if (error != NULL) return respond(request, error, "Sign in to check panel firmware");
    expire_firmware_stage();
    const esp_partition_t *running = esp_ota_get_running_partition();
    const esp_partition_t *boot = esp_ota_get_boot_partition();
    const char *status = "unavailable";
    esp_ota_img_states_t state;
    if (running != NULL && boot != NULL) {
        if (boot->address != running->address) status = "restart-required";
        else if (esp_ota_get_state_partition(running, &state) == ESP_OK) {
            if (state == ESP_OTA_IMG_VALID) status = "ready";
            else if (state == ESP_OTA_IMG_PENDING_VERIFY) status = "trial";
        }
    }
    cJSON *body = cJSON_CreateObject();
    if (body == NULL || !cJSON_AddNumberToObject(body, "release", ADVATEK_OTA_RELEASE) ||
        !cJSON_AddStringToObject(body, "state", status) ||
        (!strcmp(status, "ready") && !cJSON_AddBoolToObject(body, "recoveryReady", ota_release_profile_ceiling() != 0)) ||
        !add_firmware_slot(body, "runningSlot", running) || !add_firmware_slot(body, "bootSlot", boot)) {
        cJSON_Delete(body);
        return respond(request, "503 Service Unavailable", "Firmware status unavailable");
    }
    return send_json(request, body);
}

static esp_err_t stage_firmware(httpd_req_t *request)
{
    if (!firmware_origin(request)) {
        return refuse_firmware_upload(request, "403 Forbidden", "Use the panel workspace");
    }
    firmware_upload_t upload = {.request = request};
    const char *error = auth_error(request, &upload.authority.generation);
    if (error != NULL) return refuse_firmware_upload(request, error, "Sign in to update the panel");
    if (!header_equals(request, "Content-Type", "application/octet-stream") ||
        httpd_req_get_hdr_value_len(request, "Content-Encoding") ||
        httpd_req_get_hdr_value_len(request, "Transfer-Encoding")) {
        return refuse_firmware_upload(request, "415 Unsupported Media Type", "Send the signed app file as raw bytes");
    }
    if (!ota_release_size_valid(request->content_len)) {
        return refuse_firmware_upload(request, "413 Payload Too Large", "Invalid signed app size");
    }
    upload.authority.revision = panel_profile_revision();
    upload.authority.deadline = esp_timer_get_time() + OTA_UPLOAD_US;
    discard_firmware_stage();
    const ota_stream_result_t result = ota_slot_stage(request->content_len, &upload,
        firmware_upload_authorized, receive_firmware, &firmware_pending.image);
    if (result != OTA_STREAM_OK) {
        const bool expired = !firmware_upload_authorized(&upload);
        if (expired) return refuse_firmware_upload(request, "409 Conflict", "Upload expired or panel settings changed");
        if (result == OTA_STREAM_READ) return refuse_firmware_upload(request, "400 Bad Request", "Upload interrupted");
        if (result == OTA_STREAM_NO_MEMORY) return refuse_firmware_upload(request, "503 Service Unavailable", "Insufficient memory to check the update");
        return refuse_firmware_upload(request, "422 Unprocessable Content", "File is incompatible or its signature could not be verified");
    }
    firmware_pending.authority = upload.authority;
    firmware_pending.authority.deadline = esp_timer_get_time() + OTA_STAGE_US;
    uint8_t nonce[16];
    static const char digits[] = "0123456789abcdef";
    esp_fill_random(nonce, sizeof(nonce));
    for (size_t i = 0; i < sizeof(nonce); ++i) {
        firmware_pending.token[i * 2] = digits[nonce[i] >> 4];
        firmware_pending.token[i * 2 + 1] = digits[nonce[i] & 0xf];
    }
    char release[11];
    snprintf(release, sizeof(release), "%lu", (unsigned long)firmware_pending.image.release);
    if (httpd_resp_set_hdr(request, "X-Advatek-Release", release) != ESP_OK) {
        discard_firmware_stage();
        return refuse_firmware_upload(request, "503 Service Unavailable", "Staging receipt unavailable");
    }
    const esp_err_t sent = respond(request, "201 Created", firmware_pending.token);
    if (sent != ESP_OK) discard_firmware_stage();
    return sent;
}

typedef struct {
    ota_slot_image_t image;
    controller_authority_t authority;
} firmware_activation_t;

static esp_err_t select_firmware_slot(void *context)
{
    firmware_activation_t *activation = context;
    return ota_slot_activate(&activation->image, &activation->authority, controller_authorized);
}

static esp_err_t finish_firmware_stage(httpd_req_t *request, bool activate)
{
    if (!firmware_origin(request) || request->content_len ||
        httpd_req_get_hdr_value_len(request, "Transfer-Encoding")) {
        return refuse_firmware_upload(request, "403 Forbidden", "Use the panel workspace");
    }
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error != NULL) return respond(request, error, "Sign in to update the panel");
    expire_firmware_stage();
    if (!firmware_pending.image.size || generation != firmware_pending.authority.generation ||
        !header_equals(request, "X-Advatek-Stage", firmware_pending.token)) {
        return respond(request, activate ? "409 Conflict" : "410 Gone", "Staged update is unavailable or expired");
    }
    if (!activate) {
        discard_firmware_stage();
        return respond(request, "200 OK", "Staged file cleared");
    }

    firmware_activation_t activation = {.image = firmware_pending.image, .authority = firmware_pending.authority};
    const int64_t deadline = esp_timer_get_time() + OTA_ACTIVATE_US;
    if (deadline < activation.authority.deadline) activation.authority.deadline = deadline;
    memset(&firmware_pending, 0, sizeof(firmware_pending));
    const esp_err_t result = profile_auth_apply(generation, select_firmware_slot, &activation);
    ota_slot_discard(&activation.image);
    if (result != ESP_OK) {
        return respond(request, "409 Conflict", "Activation could not be confirmed. Check boot state before retrying.");
    }
    return respond(request, "200 OK", "Boot slot selected. Restart the panel to try the update.");
}

static esp_err_t activate_firmware(httpd_req_t *request) { return finish_firmware_stage(request, true); }
static esp_err_t discard_firmware(httpd_req_t *request) { return finish_firmware_stage(request, false); }
#endif

static bool receive_body(httpd_req_t *request, char *body)
{
    size_t received = 0;
    while (received < request->content_len) {
        const int count = httpd_req_recv(request, body + received, request->content_len - received);
        if (count <= 0) return false;
        received += count;
    }
    return true;
}

static uint64_t network_web_now(void) { return (uint64_t)esp_timer_get_time() / 1000; }

static esp_err_t send_services(httpd_req_t *request)
{
    panel_services_t settings;
    if (!panel_services_read(&settings)) return respond(request, "503 Service Unavailable", "Network services unavailable");
    cJSON *json = cJSON_CreateObject();
    if (!json || !cJSON_AddNumberToObject(json, "revision", settings.revision) ||
        !cJSON_AddStringToObject(json, "transport", settings.http ? "http" : "https") ||
        !cJSON_AddBoolToObject(json, "ntpEnabled", settings.ntp_enabled) ||
        !cJSON_AddStringToObject(json, "ntpServer", settings.ntp_server) ||
        !cJSON_AddBoolToObject(json, "httpsAvailable", pixlite_https_supported()) ||
        !cJSON_AddStringToObject(json, "ntpStatus", settings.ntp_enabled ? panel_time_status() : "off")) {
        cJSON_Delete(json);return respond(request, "503 Service Unavailable", "Network services unavailable");
    }
    return send_json(request, json);
}
static esp_err_t read_services(httpd_req_t *request)
{
    if (!header_equals(request, "X-Advatek-Profile", "1")) return respond(request, "403 Forbidden", "Use the panel workspace");
    const char *error = auth_error(request, NULL);
    return error ? respond(request, error, "Sign in to read network services") : send_services(request);
}

static esp_err_t set_demo(void *context)
{
    if (!pixlite_settings_reserve()) return ESP_ERR_INVALID_STATE;
    panel_demo_set(*(bool *)context);
    pixlite_settings_release();
    return ESP_OK;
}

static esp_err_t write_demo(httpd_req_t *request)
{
    if (!trusted_origin(request) || !header_equals(request, "X-Advatek-Profile", "1"))
        return respond(request, "403 Forbidden", "Use the current panel address");
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error) return respond(request, error, "Sign in to change Demo mode");
    if ((request->content_len != 4 && request->content_len != 5) ||
        !header_equals(request, "Content-Type", "application/json") ||
        httpd_req_get_hdr_value_len(request, "Content-Encoding"))
        return respond(request, "400 Bad Request", "Expected a Demo mode boolean");
    char body[6] = {0};
    if (!receive_body(request, body)) return ESP_FAIL;
    bool enabled = request->content_len == 4 && memcmp(body, "true", 4) == 0;
    if (!enabled && (request->content_len != 5 || memcmp(body, "false", 5)))
        return respond(request, "400 Bad Request", "Expected a Demo mode boolean");
    if (profile_auth_apply(generation, set_demo, &enabled) != ESP_OK)
        return respond(request, "409 Conflict", "Demo mode change not confirmed");
    return respond(request, "200 OK", enabled ? "true" : "false");
}
static esp_err_t save_services(void *context) { return panel_services_save(context); }
static esp_err_t write_services(httpd_req_t *request)
{
    if (!trusted_origin(request) || !header_equals(request, "X-Advatek-Profile", "1"))
        return respond(request, "403 Forbidden", "Use the current panel address");
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error) return respond(request, error, "Sign in to change network services");
    if (!request->content_len || request->content_len > 256 || !header_equals(request, "Content-Type", "application/json") ||
        httpd_req_get_hdr_value_len(request, "Content-Encoding"))
        return respond(request, "400 Bad Request", "Expected bounded network services settings");
    char body[257] = {0};
    if (!receive_body(request, body)) return ESP_FAIL;
    cJSON *json = bounded_json(body, request->content_len, 2) ? cJSON_ParseWithLengthOpts(body, request->content_len + 1, NULL, true) : NULL;
    panel_services_t settings = {0};
    const char *transport = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "transport"));
    const cJSON *ntp = cJSON_GetObjectItemCaseSensitive(json, "ntpEnabled");
    const bool valid = cJSON_IsObject(json) && cJSON_GetArraySize(json) == 4 &&
        uint_field(json, "revision", &settings.revision) && transport &&
        (!strcmp(transport,"http") || !strcmp(transport,"https")) && cJSON_IsBool(ntp) &&
        text_field(cJSON_GetObjectItemCaseSensitive(json,"ntpServer"),settings.ntp_server,sizeof(settings.ntp_server));
    settings.http = transport && !strcmp(transport,"http");settings.ntp_enabled = cJSON_IsTrue(ntp);
    cJSON_Delete(json);
    if (!valid || !panel_services_valid(&settings)) return respond(request,"422 Unprocessable Content","Invalid network services settings");
    const esp_err_t result = profile_auth_apply(generation, save_services, &settings);
    if (result != ESP_OK) return respond(request,"409 Conflict","Network services save unconfirmed. Read settings again.");
    return send_services(request);
}

static esp_err_t identify_panel(httpd_req_t *request)
{
    if (!trusted_origin(request) || !header_equals(request, "X-Advatek-Profile", "1"))
        return respond(request, "403 Forbidden", "Use the current panel address");
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error) return respond(request, error, "Sign in to identify this panel");
    if (request->content_len || httpd_req_get_hdr_value_len(request, "Content-Encoding"))
        return respond(request, "400 Bad Request", "Identify does not accept a request body");
    if (!panel_identify_available()) return respond(request, "503 Service Unavailable", "Panel display unavailable");
    uint32_t token;
    esp_fill_random(&token, sizeof(token));
    token |= 1u;
    if (!panel_identify_offer(token, generation, network_web_now()))
        return respond(request, "409 Conflict", "Panel identification already pending or active");
    const esp_err_t result = respond(request, "202 Accepted", "Identification requested");
    panel_identify_commit(token, result == ESP_OK && generation == profile_auth_generation(), network_web_now());
    return result;
}

static bool network_settings_json(const cJSON *json, panel_network_settings_t *settings)
{
    const char *mode = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "mode"));
    if (!cJSON_IsObject(json) || cJSON_GetArraySize(json) != 5 || !mode) return false;
    const char *names[] = {"ipv4", "netmask", "gateway", "dns"};
    uint32_t *fields[] = {&settings->address, &settings->mask, &settings->gateway, &settings->dns};
    if (!strcmp(mode, "automatic")) settings->automatic = true;
    else if (strcmp(mode, "static")) return false;
    for (unsigned i = 0; i < 4; ++i) {
        const cJSON *item = cJSON_GetObjectItemCaseSensitive(json, names[i]);
        if (cJSON_IsNull(item)) {
            if (!settings->automatic && i < 2) return false;
        } else {
            const char *text = cJSON_GetStringValue(item);
            if (settings->automatic || !text || !panel_network_parse_ipv4(text, fields[i])) return false;
        }
    }
    return panel_network_valid(settings);
}

static esp_err_t read_network_change(httpd_req_t *request)
{
    if (!header_equals(request, "X-Advatek-Profile", "1"))
        return respond(request, "403 Forbidden", "Use the panel workspace");
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error) return respond(request, error, "Sign in to read the Ethernet trial");
    if (!panel_network_web_available()) return respond(request, "503 Service Unavailable", "Network editing unavailable");
    panel_network_web_snapshot_t snapshot;
    if (!panel_network_web_read(generation, network_web_now(), &snapshot) || generation != profile_auth_generation())
        return respond(request, "409 Conflict", "Ethernet trial or credentials changed. Read again.");
    const char *phases[] = {"none", "queued", "changing", "trial", "kept", "restored", "refused", "recovery"};
    cJSON *json = cJSON_CreateObject();
    if (!json || !cJSON_AddStringToObject(json, "state", phases[snapshot.phase])) goto failed;
    if (snapshot.phase != PANEL_WEB_NONE) {
        cJSON *settings = cJSON_AddObjectToObject(json, "candidate");
        if (!cJSON_AddStringToObject(json, "token", snapshot.trial.token) ||
            !cJSON_AddNumberToObject(json, "revision", snapshot.trial.revision) ||
            !cJSON_AddNumberToObject(json, "remainingMs", snapshot.remaining_ms) || !settings ||
            !cJSON_AddStringToObject(settings, "mode", snapshot.trial.settings.automatic ? "automatic" : "static") ||
            !add_saved_ipv4(settings, "ipv4", snapshot.trial.settings.address) ||
            !add_saved_ipv4(settings, "netmask", snapshot.trial.settings.mask) ||
            !add_saved_ipv4(settings, "gateway", snapshot.trial.settings.gateway) ||
            !add_saved_ipv4(settings, "dns", snapshot.trial.settings.dns)) goto failed;
    }
    return send_json(request, json);
failed:
    cJSON_Delete(json);
    return respond(request, "503 Service Unavailable", "Ethernet trial unavailable");
}

static bool receive_network_body(httpd_req_t *request, char *body, uint64_t started)
{
    size_t received = 0;
    while (received < request->content_len) {
        uint64_t now = network_web_now();
        if (now < started || now - started >= PANEL_NETWORK_WEB_COMMAND_MS) return false;
        const size_t remaining = request->content_len - received;
        const int count = httpd_req_recv(request, body + received, remaining);
        now = network_web_now();
        if (count <= 0 || (size_t)count > remaining || now < started ||
            now - started >= PANEL_NETWORK_WEB_COMMAND_MS) return false;
        received += (size_t)count;
    }
    return true;
}

static esp_err_t write_network_change(httpd_req_t *request)
{
    const uint64_t started = network_web_now();
    if (!trusted_origin(request) || !header_equals(request, "X-Advatek-Profile", "1"))
        return respond(request, "403 Forbidden", "Use the current panel address");
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error) return respond(request, error, "Sign in to change Ethernet settings");
    if (!header_equals(request, "Content-Type", "application/json") ||
        httpd_req_get_hdr_value_len(request, "Content-Encoding") || !request->content_len || request->content_len > 512)
        return respond(request, "400 Bad Request", "Expected a bounded Ethernet command");
    char body[513] = {0};
    if (!receive_network_body(request, body, started)) {
        httpd_resp_set_hdr(request, "Connection", "close");
        const uint64_t now = network_web_now();
        if (now < started || now - started >= PANEL_NETWORK_WEB_COMMAND_MS)
            return respond(request, "409 Conflict", "Ethernet settings or credentials changed. Read again.");
        return respond(request, "400 Bad Request", "Ethernet command incomplete");
    }
    cJSON *json = bounded_json(body, request->content_len, 2) ?
        cJSON_ParseWithLengthOpts(body, request->content_len + 1, NULL, true) : NULL;
    panel_network_web_command_t command = {.generation = generation};
    const char *operation = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "operation"));
    bool valid = cJSON_IsObject(json) && cJSON_GetArraySize(json) == 3 && operation &&
        uint_field(json, "revision", &command.revision) && command.revision != 0;
    if (valid && !strcmp(operation, "apply")) {
        command.operation = PANEL_WEB_APPLY;
        valid = network_settings_json(cJSON_GetObjectItemCaseSensitive(json, "settings"), &command.settings);
        unsigned char random[16];
        esp_fill_random(random, sizeof(random));
        for (unsigned i = 0; i < sizeof(random); ++i) snprintf(command.token + i * 2, 3, "%02x", random[i]);
    } else if (valid && (!strcmp(operation, "keep") || !strcmp(operation, "restore"))) {
        command.operation = !strcmp(operation, "keep") ? PANEL_WEB_KEEP : PANEL_WEB_RESTORE;
        valid = text_field(cJSON_GetObjectItemCaseSensitive(json, "token"), command.token, sizeof(command.token));
    } else valid = false;
    cJSON_Delete(json);
    if (!valid) return respond(request, "422 Unprocessable Content", "Invalid Ethernet command");
    const uint64_t now = network_web_now();
    if (generation != profile_auth_generation() || command.revision != panel_profile_revision() ||
        now < started || now - started >= PANEL_NETWORK_WEB_COMMAND_MS)
        return respond(request, "409 Conflict", "Ethernet settings or credentials changed. Read again.");
    if (!panel_network_web_offer(&command, started))
        return respond(request, "409 Conflict", "Ethernet trial busy, unavailable or changed");
    cJSON *reply = cJSON_CreateObject();
    if (!reply || !cJSON_AddStringToObject(reply, "token", command.token)) {
        cJSON_Delete(reply);
        panel_network_web_commit(command.token, false, network_web_now());
        return respond(request, "503 Service Unavailable", "Ethernet command unavailable");
    }
    httpd_resp_set_status(request, "202 Accepted");
    const esp_err_t sent = send_json(request, reply);
    /* A failed send cancels; successful submission is still not an applied or
     * saved result. The owner revalidates and performs the operation later. */
    panel_network_web_commit(command.token, sent == ESP_OK, network_web_now());
    return sent;
}

static esp_err_t send_adar_policy(httpd_req_t *request, unsigned generation)
{
    adar_policy_t policy;
    const bool available = adar_policy_read(&policy);
    if (generation != profile_auth_generation()) return respond(request, "409 Conflict", "Administrator access changed");
    cJSON *json = cJSON_CreateObject();
    if (!json || !cJSON_AddBoolToObject(json, "available", available) ||
        (available && (!cJSON_AddBoolToObject(json, "enabled", policy.enabled) ||
        !cJSON_AddStringToObject(json, "name", policy.name) || !cJSON_AddNumberToObject(json, "epoch", policy.epoch)))) {
        cJSON_Delete(json); return respond(request, "503 Service Unavailable", "ADAR settings unavailable");
    }
    return send_json(request, json);
}

static esp_err_t read_adar_policy(httpd_req_t *request)
{
    if (!header_equals(request, "X-Advatek-Profile", "1")) return respond(request, "403 Forbidden", "Use the panel workspace");
    unsigned generation;
    const char *error = auth_error(request, &generation);
    return error ? respond(request, error, "Sign in to read ADAR settings") : send_adar_policy(request, generation);
}

static esp_err_t write_adar_policy(httpd_req_t *request)
{
    const uint64_t started = network_web_now();
    if (!trusted_origin(request) || !header_equals(request, "X-Advatek-Profile", "1"))
        return respond(request, "403 Forbidden", "Use the current panel address");
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error) return respond(request, error, "Sign in to change ADAR settings");
    if (!header_equals(request, "Content-Type", "application/json") ||
        httpd_req_get_hdr_value_len(request, "Content-Encoding") || !request->content_len || request->content_len > 256)
        return respond(request, "400 Bad Request", "Expected bounded ADAR settings");
    char body[257] = {0};
    if (!receive_network_body(request, body, started)) {
        httpd_resp_set_hdr(request, "Connection", "close");
        return respond(request, "400 Bad Request", "ADAR settings incomplete or expired");
    }
    cJSON *json = bounded_json(body, request->content_len, 1) ?
        cJSON_ParseWithLengthOpts(body, request->content_len + 1, NULL, true) : NULL;
    const cJSON *enabled = cJSON_GetObjectItemCaseSensitive(json, "enabled");
    adar_policy_t policy = {.enabled = cJSON_IsTrue(enabled)};
    uint32_t epoch;
    const bool valid = cJSON_IsObject(json) && cJSON_GetArraySize(json) == 3 && cJSON_IsBool(enabled) &&
        uint_field(json, "epoch", &epoch) && epoch &&
        text_field(cJSON_GetObjectItemCaseSensitive(json, "name"), policy.name, sizeof(policy.name)) && adar_policy_valid(&policy);
    cJSON_Delete(json);
    if (!valid) return respond(request, "422 Unprocessable Content", "Invalid ADAR settings");
    if (generation != profile_auth_generation() || network_web_now() < started ||
        network_web_now() - started >= PANEL_NETWORK_WEB_COMMAND_MS)
        return respond(request, "409 Conflict", "ADAR settings or administrator access changed");
    const esp_err_t result = adar_policy_update(generation, epoch, &policy);
    if (result != ESP_OK) return respond(request, "409 Conflict", "ADAR settings unconfirmed. Read status before trying again.");
    return send_adar_policy(request, generation);
}

typedef struct {
    int64_t epoch;
    int64_t deadline;
} clock_request_t;

static esp_err_t set_panel_clock(void *context)
{
    const clock_request_t *clock = context;
    if (esp_timer_get_time() >= clock->deadline) return ESP_ERR_INVALID_STATE;
    return pixlite_set_clock(clock->epoch);
}

static esp_err_t write_clock(httpd_req_t *request)
{
    if (!trusted_origin(request) || !header_equals(request, "X-Advatek-Profile", "1")) {
        return respond(request, "403 Forbidden", "Use the panel workspace");
    }
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error != NULL) return respond(request, error, "Sign in to set the panel clock");
    char body[10];
    if (request->content_len != sizeof(body) || !header_equals(request, "Content-Type", "text/plain") ||
        httpd_req_get_hdr_value_len(request, "Content-Encoding") ||
        httpd_req_get_hdr_value_len(request, "Transfer-Encoding")) {
        return respond(request, "400 Bad Request", "Expected UTC epoch seconds");
    }
    clock_request_t clock = {.deadline = esp_timer_get_time() + 10000000};
    if (!receive_body(request, body)) return ESP_FAIL;
    for (size_t i = 0; i < sizeof(body); ++i) {
        if (body[i] < '0' || body[i] > '9') return respond(request, "400 Bad Request", "Expected UTC epoch seconds");
        clock.epoch = clock.epoch * 10 + (body[i] - '0');
    }
    const esp_err_t result = profile_auth_apply(generation, set_panel_clock, &clock);
    if (result == ESP_ERR_INVALID_ARG) return respond(request, "400 Bad Request", "Computer clock is out of range");
    if (result == ESP_ERR_INVALID_STATE) return respond(request, "409 Conflict", "Clock update refused. Read Ethernet status.");
    if (result != ESP_OK) return respond(request, "503 Service Unavailable", "Panel clock could not be set");
    return respond(request, "204 No Content", "");
}
static esp_err_t send_operator_policy(httpd_req_t *request)
{
    const profile_operator_policy_t policy = profile_operator_policy();
    cJSON *json = cJSON_CreateObject();
    if (!json || !cJSON_AddBoolToObject(json, "enabled", policy.enabled) ||
        !cJSON_AddNumberToObject(json, "autoLockSeconds", policy.auto_lock_seconds) ||
        !cJSON_AddNumberToObject(json, "generation", policy.generation)) {
        cJSON_Delete(json);
        json = NULL;
    }
    return send_json(request, json);
}

static esp_err_t read_operator_policy(httpd_req_t *request)
{
    const char *error = auth_error(request, NULL);
    return error ? respond(request, error, "Sign in to view touchscreen lock settings") : send_operator_policy(request);
}

static esp_err_t write_operator_policy(httpd_req_t *request)
{
    if (!trusted_origin(request) || !header_equals(request, "X-Advatek-Profile", "1")) {
        return respond(request, "403 Forbidden", "Use the panel workspace");
    }
    unsigned admin_generation = 0;
    const char *error = auth_error(request, &admin_generation);
    if (error) return respond(request, error, "Sign in to change touchscreen lock settings");
    char body[161] = {0};
    const size_t length = request->content_len;
    if (!header_equals(request, "Content-Type", "application/json") || length == 0 || length >= sizeof(body)) {
        return respond(request, "400 Bad Request", "Invalid touchscreen lock settings");
    }
    if (!receive_body(request, body)) {
        mbedtls_platform_zeroize(body, sizeof(body));
        return ESP_FAIL;
    }
    cJSON *json = bounded_json(body, length, 1) ? cJSON_ParseWithLengthOpts(body, length + 1, NULL, true) : NULL;
    mbedtls_platform_zeroize(body, sizeof(body));
    const cJSON *enabled = cJSON_GetObjectItemCaseSensitive(json, "enabled");
    const cJSON *code = cJSON_GetObjectItemCaseSensitive(json, "code");
    const char *digits = cJSON_GetStringValue(code);
    uint32_t generation, seconds;
    esp_err_t result = ESP_ERR_INVALID_ARG;
    if (cJSON_IsObject(json) && cJSON_GetArraySize(json) == (code ? 4 : 3) &&
        cJSON_IsBool(enabled) && (!code || digits) && uint_field(json, "generation", &generation) &&
        uint_field(json, "autoLockSeconds", &seconds)) {
        result = profile_operator_configure(admin_generation, generation, cJSON_IsTrue(enabled), seconds,
            (const unsigned char *)digits, digits ? strlen(digits) : 0);
    }
    for (cJSON *item = json ? json->child : NULL; item; item = item->next) {
        if (cJSON_IsString(item)) mbedtls_platform_zeroize(item->valuestring, strlen(item->valuestring));
    }
    cJSON_Delete(json);
    if (result == ESP_ERR_INVALID_ARG) return respond(request, "400 Bad Request", "Use a distinct four to eight digit touchscreen passcode and a supported timeout");
    if (result == ESP_ERR_INVALID_STATE) return respond(request, "409 Conflict", "Touchscreen lock settings or administrator credentials changed. Reload settings.");
    if (result != ESP_OK) return respond(request, "500 Internal Server Error", "Touchscreen lock settings could not be stored");
    return send_operator_policy(request);
}

static esp_err_t play_controller(httpd_req_t *request, const profile_controller_t *controller,
                                controller_authority_t *authority)
{
    const size_t length = request->content_len;
    char body[1025] = {0};
    if (!receive_body(request, body)) {
        mbedtls_platform_zeroize(body, sizeof(body));
        return ESP_FAIL;
    }
    cJSON *json = bounded_json(body, length, 2) ? cJSON_ParseWithLengthOpts(body, length + 1, NULL, true) : NULL;
    mbedtls_platform_zeroize(body, sizeof(body));
    char file[PIXLITE_MEDIA_NAME_BYTES] = {0};
    char password[PIXLITE_PASSWORD_BYTES + 1] = {0};
    const cJSON *loop = cJSON_GetObjectItemCaseSensitive(json, "loop");
    const bool repeats = cJSON_IsTrue(loop);
    const char *operation = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "action"));
    pixlite_action_t action = PIXLITE_ACTION_FILE;
    pixlite_colour_selection_t colour = {0};
    unsigned intensity_output = 0, intensity_percent = 0;
    bool valid = cJSON_IsObject(json) && operation &&
        text_field(cJSON_GetObjectItemCaseSensitive(json, "password"), password, sizeof(password));
    if (valid && strcmp(operation, "file") == 0) {
        valid = cJSON_GetArraySize(json) == 4 && cJSON_IsBool(loop) &&
            text_field(cJSON_GetObjectItemCaseSensitive(json, "file"), file, sizeof(file)) && file[0];
    } else if (valid && (strcmp(operation, "blank") == 0 || strcmp(operation, "live") == 0)) {
        action = strcmp(operation, "blank") == 0 ? PIXLITE_ACTION_BLANK : PIXLITE_ACTION_LIVE;
        valid = cJSON_GetArraySize(json) == 2;
    } else if (valid && (!strcmp(operation, "intensity-set") || !strcmp(operation, "intensity-release"))) {
        const bool set = !strcmp(operation, "intensity-set");
        action = set ? PIXLITE_ACTION_INTENSITY_SET : PIXLITE_ACTION_INTENSITY_RELEASE;
        const cJSON *output = cJSON_GetObjectItemCaseSensitive(json, "output");
        const cJSON *percent = cJSON_GetObjectItemCaseSensitive(json, "percent");
        valid = cJSON_GetArraySize(json) == (set ? 4 : 3) && cJSON_IsNumber(output) &&
            output->valuedouble >= 0 && output->valuedouble < PIXLITE_INTENSITY_OUTPUTS &&
            output->valuedouble == (unsigned)output->valuedouble &&
            (!set || (cJSON_IsNumber(percent) && percent->valuedouble >= 0 && percent->valuedouble <= 100 &&
                      percent->valuedouble == (unsigned)percent->valuedouble));
        if (valid) {
            intensity_output = (unsigned)output->valuedouble;
            if (set) intensity_percent = (unsigned)percent->valuedouble;
        }
    } else if (valid && strcmp(operation, "colour") == 0) {
        action = PIXLITE_ACTION_COLOUR;
        const cJSON *channels = cJSON_GetObjectItemCaseSensitive(json, "channels");
        colour.layout.channels = cJSON_GetArraySize(channels);
        valid = parse_colour_precision(json,&colour.colour_16bit,&colour.rgb_level) &&
            cJSON_GetArraySize(json) == (cJSON_GetObjectItemCaseSensitive(json,"colorRes") ? 6 : 4) && cJSON_IsArray(channels) &&
            colour.layout.channels >= 3 && colour.layout.channels <= 5 &&
            text_field(cJSON_GetObjectItemCaseSensitive(json, "pixelType"), colour.layout.pixel_type, sizeof(colour.layout.pixel_type));
        for (size_t i = 0; valid && i < colour.layout.channels; ++i) {
            const cJSON *value = cJSON_GetArrayItem(channels, i);
            valid = cJSON_IsNumber(value) && value->valuedouble >= 0 && value->valuedouble <= panel_colour_max(colour.colour_16bit ? 16 : 0) &&
                value->valuedouble == (unsigned)value->valuedouble;
            if (valid) colour.values[i] = (unsigned)value->valuedouble;
        }
        valid = valid && pixlite_valid_colour(&colour);
    } else {
        valid = false;
    }
    if (json) {
        cJSON *entry;
        cJSON_ArrayForEach(entry, json) {
            if (cJSON_IsString(entry)) mbedtls_platform_zeroize(entry->valuestring, strlen(entry->valuestring));
        }
    }
    cJSON_Delete(json);
    if (!valid) {
        mbedtls_platform_zeroize(password, sizeof(password));
        return respond(request, "400 Bad Request", "Invalid playback request");
    }
    const pixlite_play_request_t play = {.action = action, .file = file, .loop = repeats,
        .colour = colour, .intensity_output = intensity_output, .intensity_percent = intensity_percent,
        .authorized = controller_authorized, .context = authority};
    const pixlite_play_result_t result = pixlite_play_controller(controller,
        (const unsigned char *)password, strlen(password), &play);
    mbedtls_platform_zeroize(password, sizeof(password));
    static const char *const outcomes[] = {
        [PIXLITE_PLAY_BLOCKED] = "blocked", [PIXLITE_PLAY_REJECTED] = "rejected",
        [PIXLITE_PLAY_UNKNOWN] = "unknown", [PIXLITE_PLAY_ACCEPTED] = "accepted",
        [PIXLITE_PLAY_VERIFIED] = "verified",
        [PIXLITE_PLAY_PASSWORD] = "blocked",
        [PIXLITE_PLAY_MEDIA_NOT_IN_CATALOGUE] = "blocked",
        [PIXLITE_PLAY_MEDIA_MISSING] = "rejected",
        [PIXLITE_PLAY_PLAYLIST_SCENE_MISSING] = "accepted",
    };
    cJSON *response = cJSON_CreateObject();
    if (!response || !cJSON_AddStringToObject(response, "outcome", outcomes[result])) {
        cJSON_Delete(response);
        return respond(request, "503 Service Unavailable", "Playback result unavailable. Check the controller.");
    }
    return send_json(request, response);
}

static esp_err_t controller_request(httpd_req_t *request)
{
    if (!trusted_origin(request) ||
        !header_equals(request, "X-Advatek-Profile", "1")) {
        return respond(request, "403 Forbidden", "Use the panel workspace");
    }
    controller_authority_t authority = {0};
    const char *error = auth_error(request, &authority.generation);
    if (error != NULL) return respond(request, error, "Sign in to verify the controller");
    authority.deadline = esp_timer_get_time() + PIXLITE_FOREGROUND_TIMEOUT_US;
    const bool play = request->user_ctx != NULL;
    if (play && panel_demo_enabled())
        return respond(request, "409 Conflict", "Demo mode. No output commands.");
    if (play && !pixlite_playback_enabled()) {
        return respond(request, "503 Service Unavailable", "Controller playback is disabled on this build");
    }
    char mac[13];
    if (httpd_req_get_hdr_value_str(request, "X-Advatek-Controller", mac, sizeof(mac)) != ESP_OK ||
        !header_equals(request, "Content-Type", play ? "application/json" : "text/plain") ||
        request->content_len > (play ? 1024 : PIXLITE_PASSWORD_BYTES)) {
        return respond(request, "400 Bad Request", "Invalid controller verification request");
    }

    panel_profile_t *profile = panel_memory_allocate(sizeof(*profile));
    if (profile == NULL) return respond(request, "503 Service Unavailable", "Controller list unavailable");
    panel_profile_snapshot(profile);
    char revision[11];
    snprintf(revision, sizeof(revision), "%lu", (unsigned long)profile->revision);
    if (!header_equals(request, "X-Advatek-Revision", revision)) {
        free(profile);
        return respond(request, "409 Conflict", "The saved panel profile changed. Sign in again.");
    }
    profile_controller_t controller = {0};
    authority.revision = profile->revision;
    for (size_t i = 0; i < profile->controller_count; ++i) {
        if (strcmp(profile->controllers[i].mac, mac) == 0) controller = profile->controllers[i];
    }
    free(profile);
    if (controller.mac[0] == 0) return respond(request, "404 Not Found", "Save this controller before verification");
    if (play) return play_controller(request, &controller, &authority);

    unsigned char password[PIXLITE_PASSWORD_BYTES + 1] = {0};
    if (!receive_body(request, (char *)password)) {
        mbedtls_platform_zeroize(password, sizeof(password));
        return ESP_FAIL;
    }
    if (!controller_authorized(&authority)) {
        mbedtls_platform_zeroize(password, sizeof(password));
        return respond(request, "409 Conflict", "Controller request expired or saved authorization changed.");
    }
    const bool arm = header_equals(request, "X-Advatek-Native-Playback", "1");
    const bool colour = header_equals(request, "X-Advatek-Colour-Layout", "1");
    const bool intensity = header_equals(request, "X-Advatek-Intensity", "1");
    if ((unsigned)arm + (unsigned)colour + (unsigned)intensity > 1) {
        mbedtls_platform_zeroize(password, sizeof(password));
        return respond(request, "400 Bad Request", "Choose one controller read operation");
    }
    const pixlite_native_authority_t native = {.revision = authority.revision, .generation = authority.generation,
        .authorized = controller_authorized, .context = &authority};
    pixlite_inspection_t inspection;
    const pixlite_verify_result_t result = intensity
        ? pixlite_verify_intensity_controller(&controller, password, request->content_len, &native, &inspection) : colour
        ? pixlite_verify_colour_controller(&controller, password, request->content_len, &native, &inspection) : arm
        ? pixlite_arm_native_controller(&controller, password, request->content_len, &native, &inspection)
        : pixlite_verify_controller(&controller, password, request->content_len, &native, &inspection);
    mbedtls_platform_zeroize(password, sizeof(password));
    switch (result) {
    case PIXLITE_VERIFY_OK: {
        if (!controller_authorized(&authority)) {
            cJSON_Delete(inspection.files);
            return respond(request, "409 Conflict", "Controller request expired or saved authorization changed.");
        }
        if (intensity) {
            cJSON_Delete(inspection.files);
            cJSON *response = cJSON_CreateObject();
            if (!inspection.intensity_read || !response || !add_controller_intensity(response, &inspection) ||
                !cJSON_AddBoolToObject(response, "playbackEnabled", pixlite_playback_enabled())) {
                cJSON_Delete(response);
                return respond(request, "502 Bad Gateway", "Intensity unavailable");
            }
            return send_json(request, response);
        }
        if (colour) {
            cJSON_Delete(inspection.files);
            cJSON *layout = cJSON_CreateObject();
            if (!inspection.colour_read || !layout ||
                !cJSON_AddStringToObject(layout, "pixelType", inspection.colour_layout.pixel_type) ||
                !cJSON_AddNumberToObject(layout, "channels", inspection.colour_layout.channels) ||
                !cJSON_AddBoolToObject(layout, "playbackEnabled", pixlite_playback_enabled())) {
                cJSON_Delete(layout);
                return respond(request, "502 Bad Gateway", "Pixel layout unavailable");
            }
            return send_json(request, layout);
        }
        static const char *const catalogue_states[] = {
            [PIXLITE_CATALOGUE_COMPLETE] = "complete",
            [PIXLITE_CATALOGUE_UNAVAILABLE] = "unavailable",
            [PIXLITE_CATALOGUE_NO_CARD] = "no-card",
            [PIXLITE_CATALOGUE_BUSY] = "busy",
            [PIXLITE_CATALOGUE_REFUSED] = "refused",
            [PIXLITE_CATALOGUE_LIMIT] = "limit",
        };
        cJSON *json = cJSON_CreateObject();
        cJSON *files = inspection.files ? inspection.files : cJSON_CreateNull();
        if (!json || !files || !cJSON_AddNumberToObject(json, "apiMinor", inspection.version.minor) ||
            !cJSON_AddBoolToObject(json, "playbackEnabled", pixlite_playback_enabled()) ||
            !cJSON_AddBoolToObject(json, "nativeCredentialArmed", arm) ||
            !cJSON_AddStringToObject(json, "catalogue", catalogue_states[inspection.catalogue]) ||
            !add_controller_status(json, &inspection.status) ||
            !add_controller_statistics(json, &inspection.statistics) ||
            !add_controller_intensity(json, &inspection) ||
            !add_controller_power(json, &inspection) ||
            !cJSON_AddItemToObject(json, "files", files)) {
            cJSON_Delete(files);
            cJSON_Delete(json);
            return respond(request, "503 Service Unavailable", "Response unavailable");
        }
        return send_json(request, json);
    }
    case PIXLITE_VERIFY_UNAVAILABLE:
        return respond(request, "503 Service Unavailable", arm ? "Temporary touchscreen credentials were not enabled" :
            "Approved controller trust or Ethernet unavailable");
    case PIXLITE_VERIFY_OPERATOR:
        return respond(request, "422 Unprocessable Content", "The controller's Operator account is disabled");
    case PIXLITE_VERIFY_PASSWORD:
        return respond(request, "422 Unprocessable Content", "Enter the controller's Operator password");
    case PIXLITE_VERIFY_IDENTITY:
        return respond(request, "502 Bad Gateway", "Controller identity or Operator read could not be verified");
    case PIXLITE_VERIFY_PROTOCOL:
        return respond(request, "502 Bad Gateway", "Controller API version could not be verified");
    default:
        return respond(request, "502 Bad Gateway", "Controller API request failed");
    }
}

static esp_err_t guarded_request(httpd_req_t *request, esp_err_t (*handler)(httpd_req_t *))
{
    pixlite_pause_background();
    for (unsigned attempt = 0; pixlite_background_active() && attempt < 200; ++attempt) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    if (!panel_network_reserve()) {
        httpd_resp_set_hdr(request, "Connection", "close");
        respond(request, "409 Conflict", "Panel Ethernet settings are being changed");
        return ESP_FAIL;
    }
    const esp_err_t result = handler(request);
    panel_network_release();
    return result;
}

/* Public presentation only. No profile, identities or credentials are returned. */
static esp_err_t read_interface_accent(httpd_req_t *request)
{
    char accent[8];snprintf(accent,sizeof(accent),"#%06lX",(unsigned long)panel_profile_interface_accent());
    return respond(request,"200 OK",accent);
}

static esp_err_t read_logo(httpd_req_t *request)
{
    uint8_t *record = panel_memory_allocate(PANEL_LOGO_BYTES);
    if (!record) return respond(request, "503 Service Unavailable", "Logo unavailable. Restart the panel.");
    size_t size = PANEL_LOGO_BYTES;
    const esp_err_t result = panel_logo_read(record, &size);
    if (result != ESP_OK) {free(record); return respond(request, "503 Service Unavailable", "Logo unavailable. Restart the panel.");}
    httpd_resp_set_type(request, "application/octet-stream");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    const esp_err_t sent = httpd_resp_send(request, (const char *)record, size);
    free(record);
    return sent;
}

typedef struct {uint8_t *record; size_t size; uint32_t revision; int64_t started;} logo_change_t;
static esp_err_t save_logo(void *context)
{
    const logo_change_t *change = context;
    const int64_t now = esp_timer_get_time();
    if (now < change->started || now - change->started >= 8000000 ||
        change->revision != panel_profile_revision()) return ESP_ERR_INVALID_STATE;
    return panel_logo_save(change->record, change->size);
}

static esp_err_t write_logo(httpd_req_t *request)
{
    if (!trusted_origin(request)) return respond(request, "403 Forbidden", "Sign in to change the logo.");
    const int64_t started = esp_timer_get_time();
    if (started < 0) return respond(request, "503 Service Unavailable", "Logo save unconfirmed. Reload before trying again.");
    if (!header_equals(request, "X-Advatek-Profile", "1") ||
        !header_equals(request, "Content-Type", "application/octet-stream") ||
        httpd_req_get_hdr_value_len(request, "Content-Encoding") ||
        request->content_len < 16 || request->content_len > PANEL_LOGO_BYTES)
        return respond(request, "400 Bad Request", "Invalid logo data.");
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error) return respond(request, error, "Sign in to change the logo.");
    const uint32_t revision = panel_profile_revision();
    char expected[11]; snprintf(expected, sizeof(expected), "%lu", (unsigned long)revision);
    if (!header_equals(request, "X-Advatek-Revision", expected))
        return respond(request, "409 Conflict", "Logo save unconfirmed. Reload before trying again.");
    uint8_t *record = panel_memory_allocate(request->content_len);
    if (!record) return respond(request, "503 Service Unavailable", "Logo unavailable. Restart the panel.");
    size_t received = 0;
    while (received < request->content_len) {
        const int count = httpd_req_recv(request, (char *)record + received, request->content_len - received);
        const int64_t now = esp_timer_get_time();
        if (count <= 0 || now < started || now - started >= 8000000) {
            free(record); return respond(request, "408 Request Timeout", "Logo save unconfirmed. Reload before trying again.");
        }
        received += count;
    }
    if (!panel_logo_valid(record, received)) {free(record);return respond(request, "400 Bad Request", "Invalid logo data.");}
    logo_change_t change = {.record = record, .size = received, .revision = revision, .started = started};
    const esp_err_t result = profile_auth_apply(generation, save_logo, &change);
    free(record);
    const int64_t finished = esp_timer_get_time();
    if (result != ESP_OK || generation != profile_auth_generation() || finished < started ||
        revision != panel_profile_revision() || finished - started >= 8000000)
        return respond(request, result == ESP_ERR_INVALID_VERSION ? "409 Conflict" : "503 Service Unavailable",
            "Logo save unconfirmed. Reload before trying again.");
    return read_logo(request);
}

#define GUARD_REQUEST(handler) \
    static esp_err_t guarded_##handler(httpd_req_t *request) { return guarded_request(request, handler); }
#ifdef ESP_PLATFORM
#include "panel_screensaver.h"

static esp_err_t read_labs_screensaver(httpd_req_t *request)
{
    extern const char start[] asm("_binary_labs_screensaver_webp_start");
    extern const char end[] asm("_binary_labs_screensaver_webp_end");
    httpd_resp_set_type(request, "image/webp");
    httpd_resp_set_hdr(request, "Cache-Control", "no-cache");
    return httpd_resp_send(request, start, end - start);
}

static esp_err_t read_screensaver(httpd_req_t *request)
{
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error) return respond(request, error, "Admin session expired. Sign in again.");
    const screensaver_state_t state = panel_screensaver_state();
    uint8_t *pixels = state.has_image ? panel_screensaver_buffer() : NULL;
    const bool available = pixels && panel_screensaver_read(state.revision, pixels) == ESP_OK;
    if (generation != profile_auth_generation()) {
        free(pixels);
        return respond(request, "403 Forbidden", "Admin session expired. Sign in again.");
    }
    const uint8_t header[] = {'S', 1, state.mode, available, state.revision, state.revision >> 8,
        state.revision >> 16, state.revision >> 24};
    httpd_resp_set_type(request, "application/octet-stream");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    esp_err_t sent = httpd_resp_send_chunk(request, (const char *)header, sizeof(header));
    if (sent == ESP_OK && available) sent = httpd_resp_send_chunk(request, (const char *)pixels, SCREENSAVER_BYTES);
    if (sent == ESP_OK) sent = httpd_resp_send_chunk(request, NULL, 0);
    free(pixels);
    return sent;
}

typedef struct {uint32_t revision; uint8_t mode, operation; uint8_t *pixels;} screensaver_change_t;

static esp_err_t save_screensaver(void *context)
{
    const screensaver_change_t *change = context;
    return panel_screensaver_save(change->revision, change->mode, change->operation, change->pixels);
}

static bool receive_screensaver(httpd_req_t *request, uint8_t *data, size_t size, int64_t started)
{
    while (size) {
        const int count = httpd_req_recv(request, (char *)data, size);
        const int64_t now = esp_timer_get_time();
        if (count <= 0 || now < started || now - started >= 8000000) return false;
        size -= count;
        data += count;
    }
    return true;
}

static esp_err_t write_screensaver(httpd_req_t *request)
{
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error || !trusted_origin(request))
        return respond(request, error ? error : "403 Forbidden", "Admin session expired. Sign in again.");
    uint8_t header[8];
    if (!header_equals(request, "X-Advatek-Profile", "1") ||
        !header_equals(request, "Content-Type", "application/octet-stream") ||
        httpd_req_get_hdr_value_len(request, "Content-Encoding") ||
        (request->content_len != sizeof(header) && request->content_len != sizeof(header) + SCREENSAVER_BYTES))
        return respond(request, "400 Bad Request", "Invalid screensaver data.");
    const int64_t started = esp_timer_get_time();
    if (!receive_screensaver(request, header, sizeof(header), started))
        return respond(request, "408 Request Timeout", "Settings unconfirmed. Refresh to check.");
    if (header[0] != 'S' || header[1] != 1 || header[2] > SCREENSAVER_CUSTOM || header[3] > SCREENSAVER_REMOVE ||
        ((header[3] == SCREENSAVER_UPLOAD) != (request->content_len > sizeof(header))))
        return respond(request, "400 Bad Request", "Invalid screensaver data.");
    screensaver_change_t change = {
        .revision = (uint32_t)header[4] | (uint32_t)header[5] << 8 | (uint32_t)header[6] << 16 | (uint32_t)header[7] << 24,
        .mode = header[2], .operation = header[3],
    };
    if (change.operation == SCREENSAVER_UPLOAD) {
        change.pixels = panel_screensaver_buffer();
        if (!change.pixels) return respond(request, "503 Service Unavailable", "Screensaver storage unavailable.");
        if (!receive_screensaver(request, change.pixels, SCREENSAVER_BYTES, started)) {
            free(change.pixels);
            return respond(request, "408 Request Timeout", "Settings unconfirmed. Refresh to check.");
        }
    }
    const esp_err_t result = profile_auth_apply(generation, save_screensaver, &change);
    free(change.pixels);
    if (result != ESP_OK)
        return respond(request, result == ESP_ERR_INVALID_VERSION ? "409 Conflict" : "503 Service Unavailable",
            "Settings unconfirmed. Refresh to check.");
    return read_screensaver(request);
}
GUARD_REQUEST(write_screensaver)
#endif
#ifdef ESP_PLATFORM
static esp_err_t read_osc(httpd_req_t *request)
{
    unsigned generation;
    if (!header_equals(request, "X-Advatek-Profile", "1"))
        return respond(request, "403 Forbidden", "Use the panel workspace");
    const char *error = auth_error(request, &generation);
    if (error) return respond(request, error, "Sign in to read OSC settings");
    panel_osc_config_t config;
    panel_osc_read(&config);
    char sender[16] = {0};
    if (config.port) inet_ntop(AF_INET, &config.sender, sender, sizeof(sender));
    cJSON *json = cJSON_CreateObject();
    cJSON *ids = json ? cJSON_AddArrayToObject(json, "cues") : NULL;
    bool valid = ids && cJSON_AddStringToObject(json, "sender", sender) &&
        cJSON_AddNumberToObject(json, "port", config.port) &&
        cJSON_AddNumberToObject(json, "revision", panel_profile_revision()) &&
        cJSON_AddNumberToObject(json, "oscVersion", 1);
    for (size_t i = 0; valid && i < config.count; ++i) {
        cJSON *id = cJSON_CreateString(config.cue_ids[i]);
        if (!id || !cJSON_AddItemToArray(ids, id)) { cJSON_Delete(id); valid = false; }
    }
    if (!valid || generation != profile_auth_generation()) {
        cJSON_Delete(json);
        return respond(request, "503 Service Unavailable", "OSC settings unavailable");
    }
    return send_json(request, json);
}

typedef struct { const panel_profile_t *profile; uint16_t port; uint32_t sender; bool keep_bindings; } osc_change_t;

static esp_err_t save_osc(void *context)
{
    const osc_change_t *change = context;
    if (change->profile->revision != panel_profile_revision()) return ESP_ERR_INVALID_VERSION;
    return panel_osc_save(change->sender, change->port, change->profile, change->keep_bindings);
}

static esp_err_t write_osc(httpd_req_t *request)
{
    if (!trusted_origin(request) || !header_equals(request, "X-Advatek-Profile", "1"))
        return respond(request, "403 Forbidden", "Use the current panel address");
    unsigned generation;
    const char *error = auth_error(request, &generation);
    if (error) return respond(request, error, "Sign in to change OSC settings");
    // The body reader copies the HTTP bytes only. cJSON also needs a trailing NUL.
    char body[129] = {0};
    if (!header_equals(request, "Content-Type", "application/json") ||
        httpd_req_get_hdr_value_len(request, "Content-Encoding") || !request->content_len ||
        request->content_len >= sizeof(body) || !receive_network_body(request, body, network_web_now()))
        return respond(request, "400 Bad Request", "Expected bounded OSC settings");
    cJSON *json = bounded_json(body, request->content_len, 1) ? cJSON_ParseWithLengthOpts(body, request->content_len + 1, NULL, true) : NULL;
    uint32_t port, revision, sender = 0;
    const char *source = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "sender"));
    const cJSON *keep_bindings = cJSON_GetObjectItemCaseSensitive(json, "keepBindings");
    const bool preserve = cJSON_IsTrue(keep_bindings);
    const bool valid = cJSON_IsObject(json) && cJSON_GetArraySize(json) == (keep_bindings ? 4 : 3) && source &&
        (!keep_bindings || cJSON_IsBool(keep_bindings)) &&
        uint_field(json, "port", &port) && port <= UINT16_MAX && uint_field(json, "revision", &revision) &&
        (port ? inet_pton(AF_INET, source, &sender) == 1 : !source[0] && !preserve);
    cJSON_Delete(json);
    if (!valid) return respond(request, "422 Unprocessable Content", "Specify a UDP port and sender IPv4 address, or disable OSC");
    panel_profile_t *profile = panel_memory_allocate(sizeof(*profile));
    if (!profile) return respond(request, "503 Service Unavailable", "Panel profile unavailable");
    panel_profile_snapshot(profile);
    osc_change_t change = {.profile = profile, .port = port, .sender = sender, .keep_bindings = preserve};
    const esp_err_t result = revision == profile->revision ? profile_auth_apply(generation, save_osc, &change) : ESP_ERR_INVALID_VERSION;
    free(profile);
    if (result != ESP_OK) return respond(request, "409 Conflict", "OSC settings unconfirmed. Read the saved profile and try again.");
    return read_osc(request);
}
GUARD_REQUEST(write_osc)
#endif
GUARD_REQUEST(write_profile)
GUARD_REQUEST(write_logo)
GUARD_REQUEST(write_adar_policy)
GUARD_REQUEST(discover_controllers)
GUARD_REQUEST(controller_request)
GUARD_REQUEST(change_passcode)
GUARD_REQUEST(write_operator_policy)
GUARD_REQUEST(write_clock)
GUARD_REQUEST(write_services)
GUARD_REQUEST(write_demo)
#ifdef ADVATEK_OTA_WEB_BENCH
GUARD_REQUEST(stage_firmware)
GUARD_REQUEST(activate_firmware)
GUARD_REQUEST(discard_firmware)
#endif
#undef GUARD_REQUEST

esp_err_t profile_web_register(httpd_handle_t server)
{
    const httpd_uri_t routes[] = {
        {.uri = "/profile", .method = HTTP_GET, .handler = serve_editor, .user_ctx = (void *)profile_html},
        {.uri = "/profile.js", .method = HTTP_GET, .handler = serve_editor, .user_ctx = (void *)profile_js},
        {.uri = "/api/profile", .method = HTTP_GET, .handler = read_profile},
        {.uri = "/api/identify", .method = HTTP_POST, .handler = identify_panel},
        {.uri = "/api/services", .method = HTTP_GET, .handler = read_services},
        {.uri = "/api/services", .method = HTTP_PUT, .handler = guarded_write_services},
#ifdef ESP_PLATFORM
        {.uri = "/api/osc", .method = HTTP_GET, .handler = read_osc},
        {.uri = "/api/osc", .method = HTTP_PUT, .handler = guarded_write_osc},
#endif
        {.uri = "/api/interface-accent", .method = HTTP_GET, .handler = read_interface_accent},
        {.uri = "/api/web-logo", .method = HTTP_GET, .handler = read_logo},
        {.uri = "/api/web-logo", .method = HTTP_PUT, .handler = guarded_write_logo},
#ifdef ESP_PLATFORM
        {.uri = "/api/screensaver/default", .method = HTTP_GET, .handler = read_labs_screensaver},
        {.uri = "/api/screensaver", .method = HTTP_GET, .handler = read_screensaver},
        {.uri = "/api/screensaver", .method = HTTP_PUT, .handler = guarded_write_screensaver},
#endif
        {.uri = "/api/profile", .method = HTTP_PUT, .handler = guarded_write_profile},
        {.uri = "/api/network", .method = HTTP_GET, .handler = read_network},
        {.uri = "/api/network/change", .method = HTTP_GET, .handler = read_network_change},
        {.uri = "/api/network/change", .method = HTTP_POST, .handler = write_network_change},
        {.uri = "/api/adar", .method = HTTP_GET, .handler = read_adar_policy},
        {.uri = "/api/adar", .method = HTTP_PUT, .handler = guarded_write_adar_policy},
        {.uri = "/api/last-action", .method = HTTP_GET, .handler = read_last_action},
        {.uri = "/api/observations", .method = HTTP_GET, .handler = read_observations},
        {.uri = "/api/demo", .method = HTTP_PUT, .handler = guarded_write_demo},
        {.uri = "/api/clock", .method = HTTP_PUT, .handler = guarded_write_clock},
        {.uri = "/api/discovery", .method = HTTP_POST, .handler = guarded_discover_controllers},
        {.uri = "/api/controllers/verify", .method = HTTP_POST, .handler = guarded_controller_request},
        {.uri = "/api/controllers/play", .method = HTTP_POST, .handler = guarded_controller_request, .user_ctx = (void *)"play"},
        {.uri = "/api/admin/passcode", .method = HTTP_PUT, .handler = guarded_change_passcode},
        {.uri = "/api/operator-lock", .method = HTTP_GET, .handler = read_operator_policy},
        {.uri = "/api/operator-lock", .method = HTTP_PUT, .handler = guarded_write_operator_policy},
#ifdef ADVATEK_OTA_WEB_BENCH
        {.uri = "/api/firmware", .method = HTTP_GET, .handler = read_firmware_status},
        {.uri = "/api/firmware/stage", .method = HTTP_POST, .handler = guarded_stage_firmware},
        {.uri = "/api/firmware/activate", .method = HTTP_POST, .handler = guarded_activate_firmware},
        {.uri = "/api/firmware/discard", .method = HTTP_POST, .handler = guarded_discard_firmware},
#endif
    };
    for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); i++) {
        esp_err_t result = httpd_register_uri_handler(server, &routes[i]);
        if (result != ESP_OK) {
            return result;
        }
    }
    return ESP_OK;
}
