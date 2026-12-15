/* SPDX-License-Identifier: MIT */
#ifndef PIXLITE_SOCKET_H
#define PIXLITE_SOCKET_H

#include "esp_transport_ws.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// The SDK can log upgrade URLs at debug level. An Operator token must never
// appear on the console, even when an upgrade fails.
#if !CONFIG_WS_TRANSPORT || CONFIG_LOG_MAXIMUM_LEVEL >= 4
#error "Operator WebSockets require the pinned SDK with transport debug logs disabled"
#endif

// Give the SDK's frame codec a BearSSL parent. The stock Tasmota SDK does
// not have the native HTTPS transport. Never fall back to plaintext TCP.
template<class Client>
class PixLiteSocket {
public:
    explicit PixLiteSocket(Client &client) : client_(client) {}
    PixLiteSocket(const PixLiteSocket &) = delete;
    PixLiteSocket &operator=(const PixLiteSocket &) = delete;

    ~PixLiteSocket()
    {
        if (ws_) esp_transport_destroy(ws_);
        if (parent_) esp_transport_destroy(parent_);
        // The caller owns the TLS client and closes it on scope exit.
    }

    bool open(const char *host, const char *path)
    {
        parent_ = esp_transport_init();
        if (!parent_ || esp_transport_set_context_data(parent_, this) != ESP_OK ||
            esp_transport_set_func(parent_, connect_tls, read_tls, write_tls, close_tls,
                                   poll_read, poll_write, nullptr) != ESP_OK) return false;
        ws_ = esp_transport_ws_init(parent_);
        esp_transport_ws_config_t config{};
        config.ws_path = path;
        config.propagate_control_frames = true;
        if (!ws_ || esp_transport_ws_set_config(ws_, &config) != ESP_OK ||
            esp_transport_connect(ws_, host, 4443, 1500) != 0 ||
            esp_transport_ws_get_upgrade_request_status(ws_) != 101) return false;
        ready_ = true;
        return true;
    }

    // One request at a time. Never retry a failed write or treat a late
    // acknowledgement as the answer to a subsequent request.
    int request(const char *message, char *output, int capacity)
    {
        char command[PG_COMMAND_CAPACITY];
        const size_t size = strlen(message);
        if (!ready_ || !size || size >= sizeof(command)) return -1;
        ready_ = false;
        memcpy(command, message, size); // the SDK masks in place
        deadline_ = esp_timer_get_time() + 1500000;
        constexpr auto text = static_cast<ws_transport_opcodes_t>(WS_TRANSPORT_OPCODES_FIN | WS_TRANSPORT_OPCODES_TEXT);
        if (esp_transport_ws_send_raw(ws_, text, command, size, 1500) != int(size)) return -1;
        for (unsigned frame = 0; frame < 12; ++frame) {
            int total = 0, used = 0;
            do {
                const int64_t remaining = deadline_ - esp_timer_get_time();
                if (remaining <= 0) return -1;
                const int count = esp_transport_read(ws_, output + used, total ? total - used : capacity,
                                                     (remaining + 999) / 1000);
                if (count <= 0 || esp_timer_get_time() >= deadline_) return -1;
                if (!total) {
                    if (esp_transport_ws_get_read_opcode(ws_) != WS_TRANSPORT_OPCODES_TEXT ||
                        !esp_transport_ws_get_fin_flag(ws_)) return -1;
                    total = esp_transport_ws_get_read_payload_len(ws_);
                    if (total <= 0 || total > capacity) return -1;
                }
                if (count > total - used) return -1;
                used += count;
            } while (used < total);
            output[used] = 0;
            if (pixlite_is_ws_notification(output, used)) continue;
            ready_ = true;
            return used;
        }
        return -1;
    }

private:
    using Handle = esp_transport_handle_t;
    static PixLiteSocket &self(Handle t)
    {
        return *static_cast<PixLiteSocket *>(esp_transport_get_context_data(t));
    }
    static int connect_tls(Handle t, const char *host, int port, int timeout)
    {
        auto &s = self(t);
        if (!s.client_.connect(host, port, timeout)) return -1;
        s.deadline_ = esp_timer_get_time() + 1500000;
        return 0;
    }
    static int poll_read(Handle t, int timeout)
    {
        auto &s = self(t);
        const int64_t end = esp_timer_get_time() + int64_t(timeout) * 1000;
        while (esp_timer_get_time() < s.deadline_) {
            if (s.client_.available() > 0) return 1;
            if (!s.client_.connected()) return -1;
            if (esp_timer_get_time() >= end) break;
            vTaskDelay(1);
        }
        return 0;
    }
    static int read_tls(Handle t, char *out, int len, int timeout)
    {
        const int ready = poll_read(t, timeout);
        return ready > 0 ? self(t).client_.read(reinterpret_cast<uint8_t *>(out), len) : ready;
    }
    static int poll_write(Handle t, int)
    {
        auto &s = self(t);
        return esp_timer_get_time() < s.deadline_ && s.client_.connected() ? 1 : -1;
    }
    static int write_tls(Handle t, const char *data, int len, int timeout)
    {
        if (len <= 0 || poll_write(t, timeout) <= 0) return -1;
        return self(t).client_.write(reinterpret_cast<const uint8_t *>(data), len) == size_t(len) ? len : -1;
    }
    static int close_tls(Handle t)
    {
        self(t).client_.stop();
        return 0;
    }

    Client &client_;
    Handle parent_ = nullptr, ws_ = nullptr;
    int64_t deadline_ = 0;
    bool ready_ = false;
};
#endif
