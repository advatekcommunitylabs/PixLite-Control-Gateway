/* Keep the fixture checks active in the gateway's Release host build. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "adar_wire.h"

int main(void)
{
    static const uint8_t fixture[] = {
        'D','i','s','c','P','r','o','t', 0x12,0x01, 0x01,0x01,
        0x50,0x69,0x78,0x33, 0,0,0,42, 0,0,0,0,0,1, 0,0,0,0,0,5,
        0,1, 0,0,0,0,0,3
    };
    adar_request_t parsed;
    assert(adar_decode_request(fixture, sizeof(fixture), &parsed));
    assert(parsed.family == ADAR_PIXLITE_MK3_FAMILY && parsed.oem == 42 && parsed.excluded_count == 1);
    uint8_t mac[ADAR_MAC_BYTES] = {0,0,0,0,0,1};
    assert(adar_matches_request(&parsed, ADAR_PIXLITE_MK3_FAMILY, 42, mac));
    assert(!adar_matches_request(&parsed, 1, 42, mac));
    assert(!adar_matches_request(&parsed, ADAR_PIXLITE_MK3_FAMILY, 43, mac));
    mac[5] = 3;
    assert(!adar_matches_request(&parsed, ADAR_PIXLITE_MK3_FAMILY, 42, mac));
    mac[5] = 5;
    assert(adar_matches_request(&parsed, ADAR_PIXLITE_MK3_FAMILY, 42, mac));
    mac[5] = 6;
    assert(!adar_matches_request(&parsed, ADAR_PIXLITE_MK3_FAMILY, 42, mac));
    mac[5] = 0;
    assert(!adar_matches_request(&parsed, ADAR_PIXLITE_MK3_FAMILY, 42, mac));

    uint8_t encoded[ADAR_REQUEST_BYTES + ADAR_MAX_EXCLUDED * ADAR_MAC_BYTES + 1];
    assert(adar_encode_request(&parsed, encoded, sizeof(fixture) - 1) == 0);
    assert(adar_encode_request(&parsed, encoded, sizeof(encoded)) == sizeof(fixture));
    assert(memcmp(fixture, encoded, sizeof(fixture)) == 0);
    for (size_t i = 0; i < sizeof(fixture); ++i) assert(!adar_decode_request(fixture, i, &parsed));
    assert(parsed.oem == 42);
    assert(!adar_decode_request(encoded, sizeof(fixture) + 1, &parsed));
    const size_t bad_header[] = {0, 8, 10, 11};
    for (size_t i = 0; i < sizeof(bad_header) / sizeof(*bad_header); ++i) {
        const size_t at = bad_header[i];
        encoded[at] ^= 1;
        assert(!adar_decode_request(encoded, sizeof(fixture), &parsed));
        encoded[at] ^= 1;
    }
    encoded[25] = 6;
    assert(!adar_decode_request(encoded, sizeof(fixture), &parsed));
    encoded[25] = 1;
    encoded[33] = 51;
    assert(!adar_decode_request(encoded, sizeof(fixture), &parsed));

    parsed.family = parsed.oem = ADAR_WILDCARD;
    parsed.excluded_count = ADAR_MAX_EXCLUDED;
    mac[5] = 1;
    assert(adar_matches_request(&parsed, 1, 2, mac));
    const size_t longest = adar_encode_request(&parsed, encoded, sizeof(encoded));
    assert(longest == sizeof(encoded) - 1);
    assert(adar_decode_request(encoded, longest, &parsed));
    assert(parsed.excluded_count == ADAR_MAX_EXCLUDED);
    ++parsed.excluded_count;
    assert(adar_encode_request(&parsed, encoded, sizeof(encoded)) == 0);

    const uint8_t response[] = {'D','i','s','c','P','r','o','t', 0x21,0x02, 1,1, '{','}'};
    const uint8_t *payload = NULL;
    size_t bytes = 0;
    assert(adar_response_payload(response, sizeof(response), &payload, &bytes));
    assert(bytes == 2 && memcmp(payload, "{}", bytes) == 0);
    assert(!adar_response_payload(response, ADAR_HEADER_BYTES, &payload, &bytes));
    assert(!adar_response_payload(fixture, sizeof(fixture), &payload, &bytes));
    assert(!adar_response_payload(response, ADAR_MAX_RESPONSE_BYTES + 1, &payload, &bytes));
    uint8_t network[] = {'D','i','s','c','P','r','o','t',0x12,3,1,1, 2,0,0,0,0,5, 255,0,
        192,0,2,55, 255,255,255,0, 192,0,2,1};
    adar_network_request_t change;
    const uint8_t target[] = {2,0,0,0,0,5};
    assert(adar_network_request_targets(network, sizeof(network), target));
    assert(adar_network_request_targets(network, 18, target));
    assert(!adar_network_request_targets(network, 17, target));
    assert(!adar_network_request_targets(network, sizeof(network), mac));
    assert(!adar_network_request_targets(fixture, sizeof(fixture), target));
    assert(adar_decode_network_request(network, sizeof(network), &change));
    assert(change.permanent && !change.automatic && change.address == 0xc0000237 &&
        change.netmask == 0xffffff00 && change.gateway == 0xc0000201 && !memcmp(change.mac, network + 12, 6));
    assert(!adar_decode_network_request(network, sizeof(network) - 1, &change));
    network[19] = 3;
    assert(!adar_decode_network_request(network, sizeof(network), &change));
    assert(adar_decode_network_request(network, 20, &change) && change.automatic && !change.address);
    network[19] = 1;
    assert(!adar_decode_network_request(network, 20, &change));
    network[19] = 3; network[10] = 2;
    assert(!adar_decode_network_request(network, 20, &change));
    network[10] = 1; network[18] = 0;
    assert(adar_decode_network_request(network, 20, &change) && !change.permanent);
    uint8_t acknowledgement[20];
    assert(adar_encode_network_response(change.mac, 2, acknowledgement, sizeof(acknowledgement)) == 20);
    assert(!memcmp(acknowledgement, "DiscProt\x21\x04\x01\x01", 12) &&
        !memcmp(acknowledgement + 12, change.mac, 6) && acknowledgement[18] == 0 && acknowledgement[19] == 2);
    assert(!adar_encode_network_response(change.mac, 3, acknowledgement, sizeof(acknowledgement)));
    assert(!adar_encode_network_response(change.mac, 0, acknowledgement, 19));
    puts("ADAR framing, discovery filters and exact network request/response codecs passed.");
}
