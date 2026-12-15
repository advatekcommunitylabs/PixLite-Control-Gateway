option(ADVATEK_WIFI_BENCH "Enable a USB-only Wi-Fi association test" OFF)
include("${CMAKE_CURRENT_LIST_DIR}/advatek_shared_sources.cmake")
idf_component_register(
    SRCS "main.c" "panel_colour_ui.c" "web_preview.c" "profile_web.c" "panel_profile.c" "profile_auth.c" "profile_identity.c"
        "panel_network.c" "panel_network_web.c" "panel_network_store.c" "panel_network_eth.c" "panel_observer.c" "panel_factory_reset.c"
        "panel_logo.c" "panel_logo_codec.c" "panel_i18n.c" "panel_identify.c" "panel_screensaver.c"
        "panel_services.c" "panel_services_policy.c" "panel_services_ui.c" "panel_time.c" "panel_osc.c"
        "fonts/panel_latin_12.c" "fonts/panel_latin_14.c" "fonts/panel_latin_16.c" "fonts/panel_latin_18.c" "fonts/panel_latin_20.c" "fonts/panel_latin_26.c"
        "adar_discovery.c" "adar_panel_reply.c" "adar_responder.c" "adar_control.c" "adar_policy_store.c"
        "pixlite_verify.c" "gui/lvgl_rt_tuning.c" ${ADVATEK_SHARED_SOURCES}
    INCLUDE_DIRS "." "gui"
    PRIV_REQUIRES app_update board_bsp bootloader_support esp_driver_gptimer esp_event esp_eth esp_netif esp_http_server
        esp_app_format esp_http_client esp_hw_support esp_partition esp_timer json lwip mbedtls nvs_flash spiffs tcp_transport
        esp_wifi esp_driver_usb_serial_jtag
    EMBED_TXTFILES "profile.html" "profile.js"
    EMBED_FILES "labs_screensaver.rgb565" "labs_screensaver.webp"
)
if(ADVATEK_WIFI_BENCH)
    target_sources(${COMPONENT_LIB} PRIVATE "panel_wifi_bench.c")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE ADVATEK_WIFI_BENCH=1)
endif()

# Observe static-client ARP failures that the pinned lwIP ACD timer otherwise ignores.
target_link_options(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=etharp_acd_probe" "-Wl,--wrap=etharp_acd_announce")

if(NOT CONFIG_PARTITION_TABLE_CUSTOM OR NOT CONFIG_PARTITION_TABLE_CUSTOM_FILENAME STREQUAL "partitions.provisioned-v2.csv")
    message(FATAL_ERROR "Shared panel profiles require partitions.provisioned-v2.csv; migrate the flash layout over USB first")
endif()

if(NOT CONFIG_LV_MEM_CUSTOM AND CONFIG_LV_MEM_SIZE_KILOBYTES LESS 96)
    message(FATAL_ERROR "The panel display needs at least 96 KiB of LVGL heap. Update the existing SDK config.")
endif()

if(CONFIG_LV_MEM_CUSTOM OR NOT CONFIG_LV_MEM_ADDR EQUAL 0 OR NOT CONFIG_SPIRAM_USE_MALLOC)
    message(FATAL_ERROR "The panel requires a bounded LVGL pool allocated in PSRAM")
endif()
if(NOT CONFIG_SPIRAM_XIP_FROM_PSRAM OR NOT CONFIG_SPIRAM_FETCH_INSTRUCTIONS OR NOT CONFIG_SPIRAM_RODATA)
    message(FATAL_ERROR "The RGB bounce-buffer display requires PSRAM XiP to remain active during NVS saves. Update the existing SDK config.")
endif()
idf_component_get_property(panel_lvgl_lib lvgl__lvgl COMPONENT_LIB)
target_include_directories(${panel_lvgl_lib} PRIVATE "${CMAKE_CURRENT_LIST_DIR}")
target_compile_definitions(${panel_lvgl_lib} PRIVATE
    LV_MEM_POOL_INCLUDE="lvgl_pool.h" LV_MEM_POOL_ALLOC=advatek_lvgl_pool_alloc)

if(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE)
    target_sources(${COMPONENT_LIB} PRIVATE "ota_boot.c")
endif()

if(CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT)
    if(NOT ADVATEK_PROVISIONED_IDENTITY OR NOT CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE OR
       NOT CONFIG_IDF_TARGET_ESP32S3 OR NOT CONFIG_SECURE_SIGNED_APPS_RSA_SCHEME OR
       NOT CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT OR CONFIG_SECURE_BOOT_BUILD_SIGNED_BINARIES OR
       CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK)
        message(FATAL_ERROR "Signed panel apps require provisioned identity, rollback, RSA update verification and external signing")
    endif()
    if(NOT "${ADVATEK_OTA_RELEASE}" MATCHES "^[1-9][0-9]*$" OR ADVATEK_OTA_RELEASE GREATER 4294967295)
        message(FATAL_ERROR "Set ADVATEK_OTA_RELEASE to a positive 32-bit release sequence")
    endif()
    target_sources(${COMPONENT_LIB} PRIVATE "ota_release.c" "ota_stream.c" "ota_slot.c")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE ADVATEK_OTA_RELEASE=${ADVATEK_OTA_RELEASE})
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-u advatek_ota_release")
endif()

option(ADVATEK_OTA_WEB_BENCH "Expose signed OTA endpoints for isolated bench qualification" OFF)
if(ADVATEK_OTA_WEB_BENCH)
    if(NOT CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT)
        message(FATAL_ERROR "Bench OTA endpoints require the signed-update configuration")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE ADVATEK_OTA_WEB_BENCH=1)
endif()

if(DEFINED ADVATEK_PIXLITE_CA)
    if(NOT EXISTS "${ADVATEK_PIXLITE_CA}" OR IS_DIRECTORY "${ADVATEK_PIXLITE_CA}" OR
       CONFIG_ESP_TLS_INSECURE OR CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY OR
       NOT CONFIG_MBEDTLS_HAVE_TIME_DATE OR NOT CONFIG_ESP_HTTP_CLIENT_ENABLE_HTTPS)
        message(FATAL_ERROR "PixLite verification requires an approved CA file and HTTPS with certificate dates checked")
    endif()
    configure_file("${ADVATEK_PIXLITE_CA}" "${CMAKE_CURRENT_BINARY_DIR}/pixlite_ca.pem" COPYONLY)
    target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_BINARY_DIR}/pixlite_ca.pem" TEXT)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE ADVATEK_PIXLITE_TRUST=1)
endif()

if(ADVATEK_PIXLITE_PLAYBACK)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE ADVATEK_PIXLITE_PLAYBACK=1)
endif()

set(adar_identity_options ADVATEK_ADAR_FAMILY ADVATEK_ADAR_OEM ADVATEK_ADAR_FW_CHECK_BIT)
set(adar_compatibility_default OFF)
if(CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT AND
   NOT DEFINED ADVATEK_ADAR_FAMILY AND NOT DEFINED ADVATEK_ADAR_OEM AND NOT DEFINED ADVATEK_ADAR_FW_CHECK_BIT)
    set(adar_compatibility_default ON)
endif()
option(ADVATEK_ADAR_A4S_COMPATIBILITY "Build A4-S discovery and ADAR IP compatibility" ${adar_compatibility_default})
if(ADVATEK_ADAR_A4S_COMPATIBILITY)
    if(DEFINED ADVATEK_ADAR_FAMILY OR DEFINED ADVATEK_ADAR_OEM OR DEFINED ADVATEK_ADAR_FW_CHECK_BIT OR NOT CONFIG_LWIP_NETBUF_RECVINFO)
        message(FATAL_ERROR "A4-S compatibility requires packet destination info and must not replace an allocated identity")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE ADVATEK_ADAR_A4S_COMPATIBILITY=1)
endif()
set(adar_identity_definitions "")
foreach(option IN LISTS adar_identity_options)
    if(DEFINED ${option})
        if(NOT "${${option}}" MATCHES "^(0[xX][0-9a-fA-F]+|0|[1-9][0-9]*)$")
            message(FATAL_ERROR "${option} must be an unsigned decimal or hexadecimal integer")
        endif()
        list(APPEND adar_identity_definitions "${option}=${${option}}")
    endif()
endforeach()
list(LENGTH adar_identity_definitions adar_identity_count)
if(adar_identity_count)
    if(NOT adar_identity_count EQUAL 3 OR NOT CONFIG_LWIP_NETBUF_RECVINFO)
        message(FATAL_ERROR "ADAR device discovery requires all three allocated identity values and CONFIG_LWIP_NETBUF_RECVINFO")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE ${adar_identity_definitions})
endif()

if(NOT IS_DIRECTORY "${ADVATEK_WEB_ASSETS}")
    message(FATAL_ERROR "Set ADVATEK_WEB_ASSETS to the verified dist/embedded directory")
endif()
file(GLOB_RECURSE preview_inputs CONFIGURE_DEPENDS
    "${ADVATEK_WEB_ASSETS}/*.gz" "${ADVATEK_WEB_ASSETS}/asset-manifest.json")
set(preview_header "${CMAKE_CURRENT_BINARY_DIR}/web_assets.h")
if(DEFINED ADVATEK_UI_SOURCE_DIR)
    get_filename_component(web_source "${ADVATEK_UI_SOURCE_DIR}" ABSOLUTE)
else()
    get_filename_component(web_source "${ADVATEK_WEB_ASSETS}/../.." ABSOLUTE)
endif()
set(language_header "${CMAKE_CURRENT_BINARY_DIR}/panel_messages.h")
find_program(ADVATEK_LANGUAGE_NODE node REQUIRED)
add_custom_command(OUTPUT "${language_header}"
    COMMAND "${ADVATEK_LANGUAGE_NODE}" --experimental-strip-types "${web_source}/tools/export-native-language.mts" "${language_header}"
    DEPENDS "${web_source}/tools/export-native-language.mts" "${web_source}/firmware/yc-sm43p/native-messages.json"
        "${web_source}/mock/locales/fr.ts" "${web_source}/mock/locales/es.ts"
    VERBATIM)
add_custom_target(panel_language_resources DEPENDS "${language_header}")
add_dependencies(${COMPONENT_LIB} panel_language_resources)
set(layout_exporter "${web_source}/tools/export-firmware-layout.mts")
find_program(ADVATEK_NODE node REQUIRED)
set(layout_header "${CMAKE_CURRENT_BINARY_DIR}/cue_layout.h")
set(art_exporter "${web_source}/tools/export-firmware-art.mts")
set(art_header "${CMAKE_CURRENT_BINARY_DIR}/panel_art.h")
set(art_icons "${web_source}/docs/assets/primeicons")
file(GLOB art_svg CONFIGURE_DEPENDS "${art_icons}/*.svg")
add_custom_command(OUTPUT "${art_header}"
    COMMAND "${ADVATEK_NODE}" --experimental-strip-types "${art_exporter}" "${art_header}"
    DEPENDS "${art_exporter}" "${web_source}/mock/styles.css" "${web_source}/../../installer/workspace.css"
        "${web_source}/mock/assets/advatek-logo-white.webp" "${art_icons}/sources.json"
        "${art_icons}/play.svg" "${art_icons}/list.svg" "${art_icons}/stop.svg"
        "${art_icons}/arrow-right.svg" "${art_icons}/chevron-right.svg" "${art_icons}/moon.svg" ${art_svg}
    VERBATIM)
set(layout_model "${web_source}/mock/model.ts")
# The exporter also supports previously staged, single-file models.
foreach(helper IN ITEMS model-policy network colour-presets)
    if(EXISTS "${web_source}/mock/${helper}.ts")
        list(APPEND layout_model "${web_source}/mock/${helper}.ts")
    endif()
endforeach()
add_custom_command(OUTPUT "${layout_header}"
    COMMAND "${ADVATEK_NODE}" --experimental-strip-types "${layout_exporter}" "${layout_header}"
    DEPENDS "${layout_exporter}" ${layout_model}
    VERBATIM)
add_custom_command(OUTPUT "${preview_header}"
    COMMAND "${PYTHON}" "${CMAKE_CURRENT_LIST_DIR}/embed_web_assets.py"
        "${ADVATEK_WEB_ASSETS}" "${preview_header}"
    DEPENDS "${CMAKE_CURRENT_LIST_DIR}/embed_web_assets.py" ${preview_inputs}
    VERBATIM)
if(ADVATEK_PROVISIONED_IDENTITY)
    if(DEFINED ADVATEK_PROFILE_IDENTITY OR NOT CONFIG_PARTITION_TABLE_CUSTOM OR
       NOT CONFIG_PARTITION_TABLE_CUSTOM_FILENAME STREQUAL "partitions.provisioned-v2.csv")
        message(FATAL_ERROR "Provisioned identity requires partitions.provisioned-v2.csv and no embedded identity")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE ADVATEK_PROVISIONED_IDENTITY=1)
else()
    if(NOT IS_DIRECTORY "${ADVATEK_PROFILE_IDENTITY}")
        message(FATAL_ERROR "Set ADVATEK_PROFILE_IDENTITY to the private bench identity directory or enable provisioned identity")
    endif()
    set(identity_header "${CMAKE_CURRENT_BINARY_DIR}/profile_credentials.h")
    add_custom_command(OUTPUT "${identity_header}"
        COMMAND "${PYTHON}" "${CMAKE_CURRENT_LIST_DIR}/provision_profile.py"
            embed "${ADVATEK_PROFILE_IDENTITY}" "${identity_header}"
        DEPENDS "${CMAKE_CURRENT_LIST_DIR}/provision_profile.py"
            "${ADVATEK_PROFILE_IDENTITY}/panel-cert.pem" "${ADVATEK_PROFILE_IDENTITY}/panel-key.pem"
            "${ADVATEK_PROFILE_IDENTITY}/panel-address.txt" "${ADVATEK_PROFILE_IDENTITY}/panel-code.txt"
        VERBATIM)
    target_sources(${COMPONENT_LIB} PRIVATE "${identity_header}")
endif()
target_sources(${COMPONENT_LIB} PRIVATE "${preview_header}" "${layout_header}" "${art_header}")
target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
