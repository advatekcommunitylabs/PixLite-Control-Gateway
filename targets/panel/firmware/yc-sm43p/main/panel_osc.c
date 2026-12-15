#include "panel_osc.h"
#include "pixlite_input.h"
#include "pixlite_cues.h"

unsigned panel_osc_cue_number(const uint8_t *data, size_t size)
{
    char alias[PG_CUE_ALIAS_CAPACITY];
    // Both prefixes resolve through the same stored cue IDs, including after a reorder.
    if (!pg_osc_cue(data, size, alias) && !pg_osc_cue_at(data, size, "/screen/cue/", alias)) return 0;
    return pg_osc_slot(alias, PG_CUE_LIMIT, NULL);
}

bool panel_osc_find_cue(const panel_profile_t *profile, const char *id, size_t *page, size_t *index)
{
    bool found = false;
    for (size_t p = 0; p < profile->page_count; ++p) {
        for (size_t i = 0; i < profile->pages[p].cue_count; ++i) {
            const profile_cue_t *cue = &profile->pages[p].cues[i];
            if (strcmp(id, cue->id)) continue;
            if (found || !cue->visible) return false;
            *page = p;
            *index = i;
            found = true;
        }
    }
    return found;
}

#ifdef ESP_PLATFORM
#include "pixlite_osc_udp.h"
#include "freertos/FreeRTOS.h"
#include "lwip/inet.h"
#include "nvs.h"
#include "ota_boot.h"

static const char namespace[] = "advatek_osc";
static const uint32_t record_version = 1;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static panel_osc_config_t current;
static unsigned generation;
static pg_osc_udp_t receiver = PG_OSC_UDP_INITIALIZER;

static bool valid_config(const panel_osc_config_t *config)
{
    if (!config->port) return !config->sender && !config->count;
    const uint32_t sender = ntohl(config->sender);
    if (!sender || (sender >> 24) == 127 || (sender >> 24) >= 224 ||
        !config->count || config->count > PG_CUE_LIMIT) return false;
    for (size_t i = 0; i < config->count; ++i) {
        if (!config->cue_ids[i][0] || !memchr(config->cue_ids[i], 0, PROFILE_CUE_ID_BYTES)) return false;
        for (size_t j = 0; j < i; ++j)
            if (!strcmp(config->cue_ids[i], config->cue_ids[j])) return false;
    }
    return true;
}

void panel_osc_start(void)
{
    panel_osc_config_t saved;
    nvs_handle_t store;
    if (nvs_open_from_partition("panel_cfg", namespace, NVS_READONLY, &store) != ESP_OK) return;
    uint32_t version = 0;
    size_t size = sizeof(saved);
    if (nvs_get_u32(store, "version", &version) == ESP_OK && version == record_version &&
        nvs_get_blob(store, "bindings", &saved, &size) == ESP_OK && size == sizeof(saved) && valid_config(&saved)) {
        current = saved;
        ++generation;
    }
    nvs_close(store);
}

void panel_osc_read(panel_osc_config_t *config)
{
    portENTER_CRITICAL(&lock);
    *config = current;
    portEXIT_CRITICAL(&lock);
}

esp_err_t panel_osc_save(uint32_t sender, uint16_t port, const panel_profile_t *profile, bool keep_bindings)
{
#ifdef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    if (!ota_boot_profile_write_allowed()) return ESP_ERR_INVALID_STATE;
#endif
    panel_osc_config_t next = {.sender = sender, .port = port};
    if (port && keep_bindings) {
        // A network-only change must keep the cue IDs and slot numbers intact.
        panel_osc_read(&next);
        next.sender = sender;
        next.port = port;
    } else if (port) {
        for (size_t p = 0; p < profile->page_count; ++p) {
            for (size_t i = 0; i < profile->pages[p].cue_count; ++i) {
                const profile_cue_t *cue = &profile->pages[p].cues[i];
                if (next.count >= PG_CUE_LIMIT) return ESP_ERR_INVALID_SIZE;
                strcpy(next.cue_ids[next.count++], cue->id);
            }
        }
    }
    if (!valid_config(&next)) return ESP_ERR_INVALID_ARG;
    nvs_handle_t store;
    esp_err_t result = nvs_open_from_partition("panel_cfg", namespace, NVS_READWRITE, &store);
    if (result != ESP_OK) return result;
    result = nvs_set_u32(store, "version", record_version);
    if (result == ESP_OK) result = nvs_set_blob(store, "bindings", &next, sizeof(next));
    if (result == ESP_OK) result = nvs_commit(store);
    nvs_close(store);
    portENTER_CRITICAL(&lock);
    // An uncertain save must not leave an old sender or mapping armed.
    current = result == ESP_OK ? next : (panel_osc_config_t){0};
    ++generation;
    portEXIT_CRITICAL(&lock);
    return result;
}

bool panel_osc_generation_matches(unsigned received_generation)
{
    portENTER_CRITICAL(&lock);
    const bool matches = generation == received_generation;
    portEXIT_CRITICAL(&lock);
    return matches;
}

bool panel_osc_receive(const char *ethernet_ip, char id[PROFILE_CUE_ID_BYTES], unsigned *received_generation)
{
    const uint32_t address = ethernet_ip ? inet_addr(ethernet_ip) : 0;
    portENTER_CRITICAL(&lock);
    const unsigned epoch = generation;
    const uint16_t port = current.port;
    const uint32_t sender = current.sender;
    portEXIT_CRITICAL(&lock);
    if (!pg_osc_udp_sync(&receiver, sender ? address : 0, port, epoch)) return false;

    for (unsigned attempt = 0; attempt < 4; ++attempt) {
        uint8_t packet[PG_OSC_MAX_PACKET + 1];
        const int bytes = pg_osc_udp_read(&receiver, sender, packet);
        if (!bytes) return false;
        if (bytes < 0) continue;
        const unsigned number = panel_osc_cue_number(packet, (size_t)bytes);
        if (!number) continue;
        portENTER_CRITICAL(&lock);
        const bool mapped = id && epoch == generation && number <= current.count;
        if (mapped) memcpy(id, current.cue_ids[number - 1], PROFILE_CUE_ID_BYTES);
        portEXIT_CRITICAL(&lock);
        if (mapped) {
            *received_generation = epoch;
            return true;
        }
    }
    return false;
}
#endif
