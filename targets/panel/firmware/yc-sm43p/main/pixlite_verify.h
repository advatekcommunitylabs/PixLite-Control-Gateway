#pragma once

#include "panel_profile.h"
#include "pixlite_wire.h"

/* A controller can require a new certificate check for every HTTPS reply. */
enum { PIXLITE_PASSWORD_BYTES = 127, PIXLITE_FOREGROUND_TIMEOUT_US = 15000000 };
bool pixlite_api_ready(void);
bool pixlite_https_supported(void);
bool pixlite_settings_reserve(void);
void pixlite_settings_release(void);
esp_err_t pixlite_set_ntp_clock(int64_t epoch, uint32_t settings_revision);

typedef enum {
    PIXLITE_VERIFY_OK,
    PIXLITE_VERIFY_UNAVAILABLE,
    PIXLITE_VERIFY_TRANSPORT,
    PIXLITE_VERIFY_PROTOCOL,
    PIXLITE_VERIFY_OPERATOR,
    PIXLITE_VERIFY_PASSWORD,
    PIXLITE_VERIFY_IDENTITY,
    PIXLITE_VERIFY_UNSUPPORTED,
    PIXLITE_VERIFY_BUSY,
} pixlite_verify_result_t;

typedef struct {
    pixlite_version_t version;
    pixlite_catalogue_result_t catalogue;
    cJSON *files;
    pixlite_status_t status;
    pixlite_statistics_t statistics;
    bool statistics_read;
    pixlite_intensity_t intensity;
    bool intensity_read;
    pixlite_power_t power;
    bool power_read;
    pixlite_colour_layout_t colour_layout;
    bool colour_read;
} pixlite_inspection_t;

typedef enum {
    PIXLITE_ACTION_FILE,
    PIXLITE_ACTION_BLANK,
    PIXLITE_ACTION_LIVE,
    PIXLITE_ACTION_INTENSITY_SET,
    PIXLITE_ACTION_INTENSITY_RELEASE,
    PIXLITE_ACTION_COLOUR,
} pixlite_action_t;

typedef struct {
    pixlite_action_t action;
    const char *file;
    bool loop;
    unsigned intensity_output, intensity_percent;
    pixlite_colour_selection_t colour;
    bool (*authorized)(void *context);
    void *context;
} pixlite_play_request_t;

typedef struct {
    uint32_t revision;
    unsigned generation;
    bool (*authorized)(void *context);
    void *context;
    bool background;
} pixlite_native_authority_t;

typedef struct {
    pixlite_catalogue_result_t state;
    pixlite_status_t status;
    pixlite_power_capability_t power;
    size_t count, hidden_count;
    /* Visible files start at the front. Hidden names are retained from the end. */
    char files[PIXLITE_MAX_MEDIA][PIXLITE_MEDIA_NAME_BYTES];
} pixlite_native_catalogue_t;

typedef enum {
    PIXLITE_PLAY_BLOCKED,
    PIXLITE_PLAY_REJECTED,
    PIXLITE_PLAY_UNKNOWN,
    PIXLITE_PLAY_ACCEPTED,
    PIXLITE_PLAY_VERIFIED,
    PIXLITE_PLAY_PASSWORD,
    PIXLITE_PLAY_MEDIA_NOT_IN_CATALOGUE,
    PIXLITE_PLAY_MEDIA_MISSING,
    PIXLITE_PLAY_PLAYLIST_SCENE_MISSING,
} pixlite_play_result_t;

bool pixlite_playback_enabled(void);
void pixlite_pause_background(void);
bool pixlite_background_active(void);
unsigned pixlite_native_credential_epoch(void);
bool pixlite_clock_ready(void);
esp_err_t pixlite_set_clock(int64_t epoch);
pixlite_play_result_t pixlite_play_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_play_request_t *play);

pixlite_verify_result_t pixlite_verify_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection);
pixlite_verify_result_t pixlite_verify_colour_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection);
pixlite_verify_result_t pixlite_verify_intensity_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection);
pixlite_verify_result_t pixlite_arm_native_controller(const profile_controller_t *controller,
    const unsigned char *password, size_t length, const pixlite_native_authority_t *authority,
    pixlite_inspection_t *inspection);
// The caller owns all rows and controller snapshots until the batch returns.
// Only one row may target a given MAC or address.
typedef struct {
    const profile_controller_t *controller;
    pixlite_play_request_t request;
    pixlite_play_result_t result;
} pixlite_native_row_t;

void pixlite_play_native_batch(pixlite_native_row_t *rows, size_t count, uint32_t revision, unsigned generation);
pixlite_play_result_t pixlite_play_native_controller(const profile_controller_t *controller,
    uint32_t revision, unsigned generation, const pixlite_play_request_t *play);
pixlite_verify_result_t pixlite_read_native_statistics(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_statistics_t *statistics);
pixlite_verify_result_t pixlite_read_native_power(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_power_t *power);
pixlite_verify_result_t pixlite_read_native_intensity(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_intensity_t *intensity);
pixlite_verify_result_t pixlite_read_native_status(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_status_t *status);
pixlite_verify_result_t pixlite_read_native_colour_layout(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_colour_layout_t *layout);
pixlite_verify_result_t pixlite_read_native_catalogue(const profile_controller_t *controller,
    const pixlite_native_authority_t *authority, pixlite_native_catalogue_t *catalogue);
void pixlite_prune_native_credentials(uint32_t revision, unsigned generation);
