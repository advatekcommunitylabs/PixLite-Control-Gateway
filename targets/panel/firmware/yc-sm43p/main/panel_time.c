#include "panel_services.h"
#include "pixlite_verify.h"
#include "board_ethernet_ch390.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <string.h>
#include <sys/time.h>

enum { TIME_OFF, TIME_WAITING, TIME_SYNCED, TIME_UNAVAILABLE };
static atomic_uint phase, runtime_revision;
static atomic_bool task_started;
static atomic_flag pending_lock = ATOMIC_FLAG_INIT;
static struct {int64_t epoch, received; unsigned revision; bool valid;} pending;

/* Override IDF's weak clock writer. Never move the wall clock in the TCP/IP
 * task during an active controller TLS transaction. The worker uses the same
 * exclusive clock gate as an authenticated browser clock update. */
void sntp_sync_time(struct timeval *time)
{
    const unsigned revision = atomic_load(&runtime_revision);
    const int64_t now = esp_timer_get_time();
    if (!time || !revision || now < 0 || time->tv_sec < INT64_C(1767225600) ||
        time->tv_sec >= INT64_C(4102444800) || time->tv_usec < 0 || time->tv_usec >= 1000000 ||
        atomic_flag_test_and_set(&pending_lock)) return;
    pending.epoch = time->tv_sec; pending.received = now; pending.revision = revision; pending.valid = true;
    atomic_flag_clear(&pending_lock);
}

const char *panel_time_status(void)
{
    switch (atomic_load(&phase)) {
    case TIME_OFF: return "off";
    case TIME_WAITING: return "waiting";
    case TIME_SYNCED: return "synced";
    default: return "unavailable";
    }
}

static bool wired_ready(void)
{
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("ETH_DEF");
    esp_netif_ip_info_t info;
    return netif && board_ethernet_ch390_link_up() && esp_netif_get_ip_info(netif, &info) == ESP_OK && info.ip.addr;
}

static void time_worker(void *context)
{
    (void)context;
    bool running = false; uint64_t retry_at = 0;
    panel_services_t active = {0};
    for (;;) {
        panel_services_t settings;
        const bool available = panel_services_read(&settings);
        const uint64_t now = (uint64_t)esp_timer_get_time();
        if (!available || !settings.ntp_enabled || (running && active.revision != settings.revision)) {
            atomic_store(&runtime_revision, 0);
            if (running) {esp_netif_sntp_deinit();running = false;}
            retry_at = 0;
            atomic_store(&phase, available ? TIME_OFF : TIME_UNAVAILABLE);
        }
        if (available && settings.ntp_enabled && !running) {
            if (!retry_at) atomic_store(&phase, TIME_WAITING);
            if (wired_ready() && now >= retry_at) {
                active = settings;
                esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG(active.ntp_server);
                atomic_store(&runtime_revision, active.revision);
                const esp_err_t result = esp_netif_sntp_init(&config);
                running = result == ESP_OK;
                if (!running) {
                    atomic_store(&runtime_revision, 0); atomic_store(&phase, TIME_UNAVAILABLE);
                    retry_at = now + UINT64_C(30000000);
                } else { retry_at = 0; atomic_store(&phase, TIME_WAITING); }
            }
        }
        if (running && !atomic_flag_test_and_set(&pending_lock)) {
            const bool valid = pending.valid && pending.revision == active.revision &&
                now >= (uint64_t)pending.received && now - pending.received < UINT64_C(30000000);
            const int64_t epoch = valid ? pending.epoch + (now - pending.received) / 1000000 : 0;
            const int64_t received = pending.received;
            if (!valid) pending.valid = false;
            atomic_flag_clear(&pending_lock);
            if (valid) {
                const esp_err_t result = pixlite_set_ntp_clock(epoch, active.revision);
                if (result == ESP_OK) {
                    atomic_store(&phase, TIME_SYNCED);
                    sntp_set_sync_status(SNTP_SYNC_STATUS_COMPLETED);
                }
                if (result != ESP_ERR_INVALID_STATE && !atomic_flag_test_and_set(&pending_lock)) {
                    if (pending.received == received && pending.revision == active.revision) pending.valid = false;
                    atomic_flag_clear(&pending_lock);
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

esp_err_t panel_time_start(void)
{
    if (atomic_exchange(&task_started, true)) return ESP_OK;
    if (xTaskCreate(time_worker, "panel-time", 4096, NULL, 2, NULL) == pdPASS) return ESP_OK;
    atomic_store(&task_started, false); atomic_store(&phase, TIME_UNAVAILABLE); return ESP_ERR_NO_MEM;
}
