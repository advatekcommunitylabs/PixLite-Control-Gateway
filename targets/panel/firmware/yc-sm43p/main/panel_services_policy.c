#include "panel_services.h"
#include <string.h>

void panel_services_defaults(panel_services_t *settings)
{
    *settings = (panel_services_t){.revision = 1, .http = true};
    strcpy(settings->ntp_server, "pool.ntp.org");
}

bool panel_services_valid(const panel_services_t *settings)
{
    if (!settings || !settings->revision) return false;
    size_t size = 0, label = 0;
    for (; size < PANEL_NTP_SERVER_BYTES && settings->ntp_server[size]; ++size) {
        const unsigned char c = settings->ntp_server[size];
        const bool alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (c == '.') {
            if (!label || settings->ntp_server[size - 1] == '-') return false;
            label = 0;
        } else {
            if (!alnum && (c != '-' || !label)) return false;
            if (++label > 63) return false;
        }
    }
    return size && size < PANEL_NTP_SERVER_BYTES && label && settings->ntp_server[size - 1] != '-';
}

static uint32_t word(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}
static void put(uint8_t *bytes, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) bytes[i] = value >> (8 * i);
}
static uint32_t checksum(const uint8_t *bytes)
{
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < 76; ++i) hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}
bool panel_services_encode(const panel_services_t *settings, uint8_t record[PANEL_SERVICES_RECORD_BYTES])
{
    if (!record || !panel_services_valid(settings)) return false;
    memset(record, 0, PANEL_SERVICES_RECORD_BYTES); memcpy(record, "PNS\1", 4);
    put(record + 4, settings->revision); record[8] = settings->http; record[9] = settings->ntp_enabled;
    memcpy(record + 10, settings->ntp_server, strlen(settings->ntp_server));
    put(record + 76, checksum(record)); return true;
}
bool panel_services_decode(const uint8_t *record, size_t size, panel_services_t *settings)
{
    if (!record || !settings || size != PANEL_SERVICES_RECORD_BYTES || memcmp(record, "PNS\1", 4) ||
        record[8] > 1 || record[9] > 1 || record[74] || record[75] || word(record + 76) != checksum(record)) return false;
    *settings = (panel_services_t){.revision = word(record + 4), .http = record[8] != 0, .ntp_enabled = record[9] != 0};
    memcpy(settings->ntp_server, record + 10, PANEL_NTP_SERVER_BYTES);
    const char *end = memchr(settings->ntp_server, 0, PANEL_NTP_SERVER_BYTES);
    if (!end) return false;
    for (const char *at = end; at < settings->ntp_server + PANEL_NTP_SERVER_BYTES; ++at) if (*at) return false;
    return panel_services_valid(settings);
}
