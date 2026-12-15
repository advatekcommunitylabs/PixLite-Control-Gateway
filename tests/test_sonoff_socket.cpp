/* SPDX-License-Identifier: MIT */
#include <cstddef>
#include <cstdint>
#include <cstring>
#undef NDEBUG
#include <cassert>
#include "pixlite_commands.h"

#include "esp_transport_ws.h"

// The wire parser has its own notification fixtures. Exercise frame assembly,
// a bounded wait, and refusal to reuse a socket after a lost reply here.
bool pixlite_is_ws_notification(const char *body, int n) { return n == 4 && !memcmp(body, "note", 4); }
struct Fake {
    bool connect(const char *, int, int) { return true; }
    bool connected() { return true; }
    int available() { return 1; }
    int read(uint8_t *, int) { return 0; }
    size_t write(const uint8_t *, size_t n) { return n; }
    void stop() {}
};
#include "pixlite_socket.h"
int main()
{
    const char *cases[] = {"success",  "unsolicited", "storm",  "late reply", "too large",
                           "no reply", "lost write",  "binary", "fragment",   "upgrade denied"};
    for (const auto name : cases) {
        scenario = name;
        frames = reads = sends = 0;
        Fake tls;
        PixLiteSocket<Fake> ws(tls);
        upgrade = is("upgrade denied") ? 400 : 101;
        char buf[9] = {};
        bool opened = ws.open("test", "/v1.9");
        assert(opened == (upgrade == 101));
        int n = ws.request("get", buf, 8);
        if (is("success") || is("unsolicited")) {
            assert(n == 4 && !strcmp(buf, "okay") && sends == 1);
            assert(ws.request("get", buf, 8) == 4 && sends == 2);
        } else {
            assert(n == -1 && sends == int(opened));
            assert(ws.request("get", buf, 8) == -1 && sends == int(opened));
            if (is("storm"))
                assert(frames == 12);
        }
    }
}
