#pragma once

namespace advatek {

#ifdef PIXLITE_GATEWAY_VERSION
inline constexpr const char *FIRMWARE_VERSION = PIXLITE_GATEWAY_VERSION;
#else
inline constexpr const char *FIRMWARE_VERSION = "1.0.0-beta.6";
#endif
inline constexpr const char *WEB_UI_VERSION = "1.0.0-beta.6";
inline constexpr uint16_t CONFIG_SCHEMA_VERSION = 5;
inline constexpr const char *SOURCE_REVISION = "development";

}  // namespace advatek
