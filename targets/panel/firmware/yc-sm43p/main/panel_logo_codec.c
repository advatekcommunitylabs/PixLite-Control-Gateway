#include "panel_logo.h"

static uint32_t little32(const uint8_t *p)
{ return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
uint32_t panel_logo_record_revision(const uint8_t *p) { return little32(p + 4); }
unsigned panel_logo_width(const uint8_t *p) { return p[8] | (unsigned)p[9] << 8; }
unsigned panel_logo_height(const uint8_t *p) { return p[10] | (unsigned)p[11] << 8; }

bool panel_logo_valid(const uint8_t *record, size_t size)
{
    if (!record || size < 16 || size > PANEL_LOGO_BYTES || size % 4 ||
        record[0] != 'P' || record[1] != 'L' || record[2] != 'G' || record[3] != 1) return false;
    const unsigned width = panel_logo_width(record), height = panel_logo_height(record);
    if (width > PANEL_LOGO_WIDTH || height > PANEL_LOGO_HEIGHT || (!width != !height)) return false;
    unsigned pixels = 0;
    uint32_t crc = UINT32_MAX;
    for (size_t at = 16; at < size; ++at) {
        crc ^= record[at];
        for (unsigned bit = 0; bit < 8; ++bit) crc = crc >> 1 ^ (crc & 1 ? 0xedb88320u : 0);
        if (at % 4 == 0) {
            if (!record[at] || pixels + record[at] > width * height) return false;
            pixels += record[at];
        }
    }
    return pixels == width * height && ~crc == little32(record + 12);
}

bool panel_logo_decode(const uint8_t *record, size_t size, uint8_t *pixels, size_t capacity)
{
    if (!panel_logo_valid(record, size) || !pixels ||
        capacity < panel_logo_width(record) * panel_logo_height(record) * 3u) return false;
    size_t at = 0;
    for (size_t run = 16; run < size; run += 4) for (unsigned count = 0; count < record[run]; ++count) {
        pixels[at++] = record[run + 1]; pixels[at++] = record[run + 2]; pixels[at++] = record[run + 3];
    }
    return true;
}
