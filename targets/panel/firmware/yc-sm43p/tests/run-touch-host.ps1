param(
    [Parameter(Mandatory)][string]$Lvgl,
    [Parameter(Mandatory)][string]$Compiler,
    [string]$ArtworkHeader,
    [string]$ArtworkSHA256
)

$ErrorActionPreference = 'Stop'
$lvglSource = (Resolve-Path -LiteralPath $Lvgl).Path
$cc = (Resolve-Path -LiteralPath $Compiler).Path
$project = (Resolve-Path -LiteralPath "$PSScriptRoot/../../..").Path
$build = Join-Path ([IO.Path]::GetTempPath()) ("advatek-touch-host-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $build | Out-Null
New-Item -ItemType Directory -Path "$build/mbedtls" | Out-Null
try {
    foreach ($header in 'board_ethernet_ch390.h', 'esp_event.h', 'esp_log.h', 'esp_netif.h', 'esp_random.h', 'esp_timer.h',
        'lvgl_rt_tuning.h', 'sdkconfig.h', 'withthewind_board_lvgl_init.h', 'esp_https_server.h',
        'mbedtls/platform_util.h', 'esp_system.h') {
        [IO.File]::WriteAllText((Join-Path $build $header), '')
    }
    [IO.File]::WriteAllText((Join-Path $build 'cJSON.h'), 'typedef struct cJSON cJSON;')
    & node --experimental-strip-types "$project/tools/export-firmware-layout.mts" "$build/cue_layout.h"
    if ($LASTEXITCODE) { throw 'Layout export failed' }
    if ($ArtworkHeader) {
        if ($ArtworkSHA256 -cnotmatch '\A[0-9a-f]{64}\z') { throw 'Supply the retained artwork SHA-256' }
        $retainedArtwork = (Resolve-Path -LiteralPath $ArtworkHeader).Path
        if ((Get-Item -LiteralPath $retainedArtwork).Length -gt 1048576 -or
            (Get-FileHash -LiteralPath $retainedArtwork -Algorithm SHA256).Hash.ToLowerInvariant() -cne $ArtworkSHA256) {
            throw 'Retained artwork does not match'
        }
        Copy-Item -LiteralPath $retainedArtwork -Destination "$build/panel_art.h"
        if ((Get-FileHash -LiteralPath "$build/panel_art.h" -Algorithm SHA256).Hash.ToLowerInvariant() -cne $ArtworkSHA256) {
            throw 'Retained artwork copy changed'
        }
    } else {
        if ($ArtworkSHA256) { throw 'Supply the retained artwork header path' }
        & node --experimental-strip-types "$project/tools/export-firmware-art.mts" "$build/panel_art.h"
        if ($LASTEXITCODE) { throw 'Artwork export failed' }
    }
    & node --experimental-strip-types "$project/tools/export-native-language.mts" "$build/panel_messages.h"
    if ($LASTEXITCODE) { throw 'Native language export failed' }
    $languageFonts = Get-ChildItem -LiteralPath "$PSScriptRoot/../main/fonts" -Filter '*.c' | ForEach-Object FullName
    Push-Location -LiteralPath $lvglSource
    try {
        $sources = rg --files src -g '*.c'
        if ($LASTEXITCODE) { throw 'LVGL sources were not found' }
        & $cc -I . -I $build -I "$PSScriptRoot/../main" -I "$PSScriptRoot/../../../../../core" -I "$PSScriptRoot/profile-host" -DLV_CONF_SKIP -DLV_MEM_SIZE=98304 `
            -DLV_USE_LOG=1 -DLV_LOG_LEVEL=3 -DLV_LOG_PRINTF=1 `
            '-DLV_ASSERT_HANDLER_INCLUDE=<stdlib.h>' '-DLV_ASSERT_HANDLER=exit(1);' `
            -DCONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=1 `
            -DLV_FONT_MONTSERRAT_12=1 -DLV_FONT_MONTSERRAT_16=1 -DLV_FONT_MONTSERRAT_18=1 `
            -DLV_FONT_MONTSERRAT_20=1 -DLV_FONT_MONTSERRAT_26=1 `
            -o "$build/touch-host.exe" "$PSScriptRoot/test_touch_host.c" "$PSScriptRoot/../main/panel_network.c" `
            "$PSScriptRoot/../main/panel_i18n.c" @languageFonts "$PSScriptRoot/../main/panel_logo_codec.c" "$PSScriptRoot/../main/panel_observer.c" "$PSScriptRoot/../main/adar_control.c" "$PSScriptRoot/../main/panel_network_web.c" "$PSScriptRoot/../main/panel_identify.c" "$PSScriptRoot/../main/panel_services_policy.c" @sources
        if ($LASTEXITCODE) { throw 'Host touch test build failed' }
        & "$build/touch-host.exe"
        if ($LASTEXITCODE) { throw "Host touch regression failed with exit $LASTEXITCODE" }
        foreach ($scenario in 'profile-error', 'frame-timeout', 'no-touch', 'operator-lock', 'edit-cues',
            'network-settings', 'network-boot', 'controller-observer', 'colour-page', 'osc-priority', 'sleep-settings', 'mode-cues', 'light-switch', 'edit-mode-cues', 'edit-colour-cues', 'group-cues', 'icon-clipping',
            'page-transitions', 'identify', 'services', 'native-pixlite-commissioning', 'native-language', 'native-language-capacity', 'global-accent', 'custom-logo', 'factory-reset', 'factory-reset-write-error', 'factory-reset-boot-error') {
            & "$build/touch-host.exe" $scenario
            if ($LASTEXITCODE) { throw "Host native regression failed: $scenario (exit $LASTEXITCODE)" }
        }
    } finally {
        Pop-Location
    }
} finally {
    # Delete only the generated files from this fresh test directory.
    Remove-Item -LiteralPath "$build/mbedtls/platform_util.h" -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath "$build/mbedtls"
    Get-ChildItem -LiteralPath $build -File | Remove-Item
    Remove-Item -LiteralPath $build
}
