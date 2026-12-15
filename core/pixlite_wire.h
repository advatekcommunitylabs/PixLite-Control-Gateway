#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "cJSON.h"
#include "pixlite_media.h"
#include "pixlite_colour_math.h"

typedef struct {
    uint8_t minor;
    bool operator_info_available;
    bool operator_enabled;
    bool operator_auth_required;
} pixlite_version_t;

typedef enum {
    PIXLITE_ACK_UNKNOWN, PIXLITE_ACK_REJECTED, PIXLITE_ACK_ACCEPTED
} pixlite_ack_t;

/* Parse GET /ver. The caller must verify transport and controller identity separately. */
bool pixlite_decode_version(const char *body, size_t length, pixlite_version_t *version);
bool pixlite_is_ws_notification(const char *body, size_t length);

/* Validate the result of a correlated constantRead for dev.macAddr and dev.prodFamily. */
bool pixlite_identity_matches(const char *body, size_t length, uint32_t id, const char *mac);

enum { PIXLITE_MAX_MEDIA = 128, PIXLITE_CATALOGUE_BYTES = 65536 };
enum { PIXLITE_STATUS_BYTES = 16384, PIXLITE_FILE_NOT_FOUND = 16 };
typedef enum {
    PIXLITE_CATALOGUE_UNAVAILABLE,
    PIXLITE_CATALOGUE_COMPLETE,
    PIXLITE_CATALOGUE_NO_CARD,
    PIXLITE_CATALOGUE_BUSY,
    PIXLITE_CATALOGUE_REFUSED,
    PIXLITE_CATALOGUE_LIMIT,
} pixlite_catalogue_result_t;

/* Only a complete, correlated result publishes an owned array, which may be empty. */
pixlite_catalogue_result_t pixlite_decode_catalogue(const char *body, size_t length, uint32_t id, cJSON **files);

typedef struct {
    const char *mode;
    const char *operation;
    char file[PIXLITE_MEDIA_NAME_BYTES];
    char playlist_item[PIXLITE_MEDIA_NAME_BYTES];
    bool has_count;
    uint16_t count;
    bool has_pause;
    bool paused;
    bool has_continuous;
    bool continuous;
    bool has_error;
    uint16_t error_code;
    bool has_colour, colour_16bit;
    unsigned colour_count;
    uint16_t colour[5];
} pixlite_status_t;

bool pixlite_decode_status(const char *body, size_t length, uint32_t id, pixlite_status_t *status);

typedef struct {
    unsigned channels;
    char pixel_type[64];
} pixlite_colour_layout_t;

typedef struct {
    pixlite_colour_layout_t layout;
    unsigned values[5];
    bool colour_16bit;
    uint32_t rgb_level; /* Encoded RGB-only dimmer; zero retains full level. */
} pixlite_colour_selection_t;

bool pixlite_decode_colour_layout(const char *body, size_t length, uint32_t id, pixlite_colour_layout_t *layout);
bool pixlite_colour_layout_matches(const pixlite_colour_layout_t *a, const pixlite_colour_layout_t *b);
bool pixlite_valid_colour(const pixlite_colour_selection_t *selection);
size_t pixlite_colour_request(uint32_t id, const pixlite_colour_selection_t *selection, char *output, size_t capacity);
bool pixlite_status_matches_colour(const pixlite_status_t *status, const pixlite_colour_selection_t *selection);

enum { PIXLITE_STATISTICS_BYTES = 2048, PIXLITE_MAX_DIAGNOSTIC_PORTS = 8 };
typedef struct {
    bool has_link, link_up, has_duplex, full_duplex;
    uint16_t speed;
} pixlite_port_statistics_t;

typedef struct {
    char address[16], netmask[16], gateway[16];
    bool has_temperature, has_cpu;
    double temperature, cpu;
    size_t port_count;
    pixlite_port_statistics_t ports[PIXLITE_MAX_DIAGNOSTIC_PORTS];
} pixlite_statistics_t;

bool pixlite_decode_statistics(const char *body, size_t length, uint32_t id, pixlite_statistics_t *statistics);

enum { PIXLITE_MAX_POWER_PORTS = 16, PIXLITE_MAX_POWER_BANKS = 2 };
typedef struct {
    unsigned ports, banks;
    bool electronic_fuse, port_voltage;
} pixlite_power_capability_t;

typedef enum {
    PIXLITE_FUSE_UNKNOWN, PIXLITE_FUSE_ACTIVE, PIXLITE_FUSE_INACTIVE,
    PIXLITE_FUSE_OVERCURRENT, PIXLITE_FUSE_BLOWN, PIXLITE_FUSE_NO_BANK_POWER,
} pixlite_fuse_state_t;

typedef struct {
    bool known;
    uint16_t value;
} pixlite_power_reading_t;

typedef struct {
    pixlite_power_reading_t current_ma, voltage_mv;
    pixlite_fuse_state_t fuse;
} pixlite_power_port_t;

typedef struct {
    pixlite_power_capability_t capability;
    pixlite_power_reading_t bank_mv[PIXLITE_MAX_POWER_BANKS];
    pixlite_power_port_t ports[PIXLITE_MAX_POWER_PORTS];
} pixlite_power_t;

/* Also checks the correlated MAC and Mk3 family. A valid unsupported reply has zero ports. */
bool pixlite_decode_power_identity(const char *body, size_t length, uint32_t id, const char *mac,
    pixlite_power_capability_t *capability);
bool pixlite_decode_power(const char *body, size_t length, uint32_t id,
    const pixlite_power_capability_t *capability, pixlite_power_t *power);

enum { PIXLITE_INTENSITY_OUTPUTS = 9 }; /* Pixels, followed by Aux 1 through Aux 8. */
typedef struct {
    bool present, high_priority;
    uint8_t live_factor, programmed_factor;
} pixlite_intensity_output_t;

typedef struct {
    pixlite_intensity_output_t outputs[PIXLITE_INTENSITY_OUTPUTS];
} pixlite_intensity_t;

bool pixlite_decode_intensity(const char *body, size_t length, uint32_t id, pixlite_intensity_t *intensity);
size_t pixlite_intensity_request(uint32_t id, unsigned output, bool release, unsigned percent,
                                char *buffer, size_t capacity);
size_t pixlite_intensity_fade_request(uint32_t id, unsigned output, bool release, unsigned percent,
                                     uint32_t duration_ms, char *buffer, size_t capacity);
bool pixlite_intensity_matches(const pixlite_intensity_t *before, const pixlite_intensity_t *after,
                               unsigned output, bool release, unsigned percent);
pixlite_ack_t pixlite_intensity_ack(const char *body, size_t length, uint32_t id);
bool pixlite_status_matches_file(const pixlite_status_t *status, const char *file, bool loop);

/* Build a file-play request from an already selected catalogue name. No network I/O. */
size_t pixlite_file_request(uint32_t id, const char *filename, bool loop,
                            char *output, size_t capacity);

/* A correlated acceptance is separate from later controller state and optical output. */
pixlite_ack_t pixlite_mode_ack(const char *body, size_t length, uint32_t id, const char *command, uint16_t *error_code);
