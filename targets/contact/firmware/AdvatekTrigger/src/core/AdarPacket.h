#pragma once

#include "pg_adar_discovery_wire.h"

namespace advatek {

inline constexpr uint16_t ADAR_PORT = 49151;
inline constexpr char ADAR_DEVICE_MULTICAST[] = "239.255.251.1";
inline constexpr char ADAR_CLIENT_MULTICAST[] = "239.255.251.2";
inline constexpr uint32_t PIXLITE_MK3_FAMILY = 0x50697833UL;  // ASCII "Pix3"

inline bool parseMac12(const char *text, uint8_t out[PG_ADAR_MAC]) {
  return pg_adar_mac12(text, out);
}

inline size_t buildAdarDiscoveryRequest(
    uint8_t *out,
    size_t capacity,
    const uint8_t *excluded,
    uint8_t excludedCount,
    const uint8_t rangeStart[PG_ADAR_MAC] = nullptr,
    const uint8_t rangeEnd[PG_ADAR_MAC] = nullptr) {
  static constexpr uint8_t first[PG_ADAR_MAC] = {};
  static constexpr uint8_t last[PG_ADAR_MAC] = {255,255,255,255,255,255};
  return pg_adar_discovery_request(UINT32_MAX, UINT32_MAX,
      rangeStart ? rangeStart : first, rangeEnd ? rangeEnd : last,
      excluded, excludedCount, out, capacity);
}

inline bool validAdarResponseHeader(const uint8_t *data, size_t length) {
  const uint8_t *payload = nullptr;
  size_t payloadLength = 0;
  return pg_adar_discovery_payload(data, length, &payload, &payloadLength) && payload[0] == '{';
}

}  // namespace advatek
