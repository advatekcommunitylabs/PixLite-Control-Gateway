/* USB-only Wi-Fi probe for signed bench builds. Credentials stay in RAM. */
#include "driver/usb_serial_jtag.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/platform_util.h"
#include <string.h>

static const char *const tag = "panel-wifi-bench";
static esp_netif_t *station;
static bool driver_ready, event_ready;

static void received_address(void *context, esp_event_base_t base, int32_t event, void *data)
{
    (void)context; (void)base; (void)event;
    const ip_event_got_ip_t *got = data;
    if (got->esp_netif != station) return;
    uint8_t mac[6];
    if (esp_wifi_get_mac(WIFI_IF_STA, mac) == ESP_OK)
        ESP_LOGI(tag, "STA ready IPv4=" IPSTR " MAC=" MACSTR, IP2STR(&got->ip_info.ip), MAC2STR(mac));
}

static void stop_station(void)
{
    if (event_ready) esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, received_address);
    event_ready = false;
    if (driver_ready) {
        esp_wifi_stop();
        esp_wifi_deinit();
    }
    driver_ready = false;
    if (station) esp_netif_destroy_default_wifi(station);
    station = NULL;
}

static esp_err_t start_station(wifi_config_t *config)
{
    stop_station();
    station = esp_netif_create_default_wifi_sta();
    // The IDF setter returns the newly assigned priority.
    if (!station || esp_netif_set_route_prio(station, 1) != 1) {
        stop_station();
        return ESP_ERR_INVALID_STATE;
    }
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    init.nvs_enable = 0;
    esp_err_t result = esp_wifi_init(&init);
    driver_ready = result == ESP_OK;
    if (result == ESP_OK) result = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, received_address, NULL);
    event_ready = result == ESP_OK;
    if (result == ESP_OK) result = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (result == ESP_OK) result = esp_wifi_set_mode(WIFI_MODE_STA);
    if (result == ESP_OK) result = esp_wifi_set_config(WIFI_IF_STA, config);
    if (result == ESP_OK) result = esp_wifi_start();
    if (result == ESP_OK) result = esp_wifi_connect();
    if (result != ESP_OK) stop_station();
    return result;
}

static int nibble(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static bool decode(const char *text, size_t length, uint8_t *value, size_t minimum, size_t maximum)
{
    if (length % 2 || length / 2 < minimum || length / 2 > maximum) return false;
    for (size_t i = 0; i < length; i += 2) {
        const int hi = nibble(text[i]), lo = nibble(text[i + 1]);
        if (hi < 0 || lo < 0 || (hi == 0 && lo == 0)) return false;
        value[i / 2] = (hi << 4) | lo;
    }
    return true;
}

static void handle(char *line)
{
    if (!strcmp(line, "WIFI OFF")) {
        stop_station();
        ESP_LOGI(tag, "STA stopped");
        return;
    }
    if (strncmp(line, "WIFI ON ", 8)) return;
    const char *ssid = line + 8;
    const char *key = strchr(ssid, ' ');
    wifi_config_t config = {.sta = {.threshold.authmode = WIFI_AUTH_WPA2_PSK, .pmf_cfg = {.capable = true}}};
    const bool valid = key && decode(ssid, key - ssid, config.sta.ssid, 1, sizeof(config.sta.ssid)) &&
        decode(key + 1, strlen(key + 1), config.sta.password, 8, sizeof(config.sta.password));
    esp_err_t result = valid ? start_station(&config) : ESP_ERR_INVALID_ARG;
    mbedtls_platform_zeroize(&config, sizeof(config));
    ESP_LOGI(tag, "STA test request: %s", esp_err_to_name(result));
}

static void command_task(void *context)
{
    (void)context;
    char line[204];
    size_t used = 0;
    bool overflow = false;
    uint8_t byte;
    while (true) {
        if (usb_serial_jtag_read_bytes(&byte, 1, portMAX_DELAY) != 1) continue;
        if (byte == '\n') {
            if (!overflow) { line[used] = 0; handle(line); }
            mbedtls_platform_zeroize(line, sizeof(line));
            used = 0;
            overflow = false;
        } else if (byte != '\r') {
            if (used < sizeof(line) - 1) line[used++] = byte;
            else overflow = true;
        }
    }
}

void panel_wifi_bench_start(void)
{
    usb_serial_jtag_driver_config_t config = {.tx_buffer_size = 512, .rx_buffer_size = 512};
    if (usb_serial_jtag_driver_install(&config) != ESP_OK ||
        xTaskCreate(command_task, "wifi-usb-probe", 5120, NULL, 2, NULL) != pdPASS) {
        ESP_LOGW(tag, "USB Wi-Fi probe unavailable");
    }
}
