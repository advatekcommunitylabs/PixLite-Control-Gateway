param(
    [Parameter(Mandatory)][string]$CJson,
    [Parameter(Mandatory)][string]$Compiler,
    [string]$UnsignedApp,
    [string]$StorageArtifacts
)

$ErrorActionPreference = 'Stop'
$cc = (Resolve-Path -LiteralPath $Compiler).Path
$cjsonSource = (Resolve-Path -LiteralPath $CJson).Path
$build = Join-Path ([IO.Path]::GetTempPath()) ("advatek-protocol-host-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path "$build/mbedtls", "$build/lwip" -Force | Out-Null
$profileArguments = @()
if ($StorageArtifacts) {
    $profileArtifactRoot = [IO.Path]::GetFullPath($StorageArtifacts)
    if (Test-Path -LiteralPath $profileArtifactRoot) { throw 'Use a new storage artifact directory' }
    New-Item -ItemType Directory -Path $profileArtifactRoot | Out-Null
    $profileArguments = @($profileArtifactRoot)
}
function Run-HostTest([string]$name, [string[]]$sources, [string[]]$arguments = @()) {
    $executable = Join-Path $build "$name.exe"
    & $cc -I $build -I "$PSScriptRoot/profile-host" -I "$PSScriptRoot/../../../../../core" -I $cjsonSource -o $executable @sources
    if ($LASTEXITCODE) { throw "$name did not compile" }
    & $executable @arguments
    if ($LASTEXITCODE) { throw "$name failed" }
}
try {
    foreach ($header in 'bootloader_random.h', 'esp_random.h', 'esp_timer.h', 'nvs.h', 'mbedtls/pkcs5.h',
        'mbedtls/platform_util.h', 'mbedtls/base64.h', 'mbedtls/sha256.h', 'lwip/sockets.h',
        'board_ethernet_ch390.h', 'esp_http_client.h', 'esp_transport_tcp.h', 'esp_transport_ws.h', 'esp_netif.h', 'esp_netif_net_stack.h', 'lwip/autoip.h', 'lwip/dhcp.h', 'lwip/netif.h', 'unistd.h',
        'esp_ota_ops.h', 'esp_log.h', 'esp_partition.h', 'esp_eth.h', 'esp_event.h', 'lwip/acd.h',
        'esp_app_desc.h', 'esp_app_format.h', 'esp_chip_info.h', 'esp_https_server.h', 'esp_http_server.h', 'esp_image_format.h', 'esp_secure_boot.h', 'strings.h', 'esp_heap_caps.h', 'esp_netif_sntp.h', 'esp_sntp.h') {
        [IO.File]::WriteAllText((Join-Path $build $header), '')
    }
    [IO.File]::WriteAllText((Join-Path $build 'profile_credentials.h'),
        'static const char profile_cert[] = "fixture", profile_key[] = "fixture", profile_origin[] = "https://192.0.2.44", profile_code[] = "314159";')
    [IO.File]::WriteAllText((Join-Path $build 'web_assets.h'),
        'static const unsigned char index_bytes[] = {1,2,3}; static const web_asset_t web_assets[] = {{"/index.html","text/html","no-store",index_bytes,3}};')
    & node --experimental-strip-types "$PSScriptRoot/../../../tools/export-firmware-layout.mts" "$build/cue_layout.h"
    if ($LASTEXITCODE) { throw 'Profile fixture layout export failed' }
    Run-HostTest 'profile-store' @("$PSScriptRoot/profile-host/test_profile.c") $profileArguments
    Run-HostTest 'group-playback' @("$PSScriptRoot/test_panel_group_playback.c")
    Run-HostTest 'panel-memory' @("$PSScriptRoot/test_panel_memory_host.c")
    Run-HostTest 'lvgl-pool' @("$PSScriptRoot/test_lvgl_pool_host.c")
    Run-HostTest 'adar' @("$PSScriptRoot/test_adar_wire.c", "$PSScriptRoot/../../../../../core/adar_wire.c")
    Run-HostTest 'adar-discovery' @("$PSScriptRoot/test_adar_discovery_host.c",
        "$PSScriptRoot/../../../../../core/adar_wire.c", "$cjsonSource/cJSON.c")
    Run-HostTest 'adar-control' @("$PSScriptRoot/test_adar_control_host.c", "$PSScriptRoot/../main/panel_network.c")
    Run-HostTest 'adar-panel' @("$PSScriptRoot/test_adar_panel_reply.c",
        "$PSScriptRoot/../main/adar_panel_reply.c", "$PSScriptRoot/../../../../../core/adar_wire.c", "$cjsonSource/cJSON.c")
    Run-HostTest 'adar-responder' @("$PSScriptRoot/test_adar_responder_host.c",
        "$PSScriptRoot/../main/adar_panel_reply.c", "$PSScriptRoot/../../../../../core/adar_wire.c", "$PSScriptRoot/../main/panel_network.c", "$cjsonSource/cJSON.c")
    Run-HostTest 'adar-dual-role' @("$PSScriptRoot/test_adar_dual_role_host.c",
        "$PSScriptRoot/../main/adar_panel_reply.c", "$PSScriptRoot/../../../../../core/adar_wire.c", "$PSScriptRoot/../main/panel_network.c", "$cjsonSource/cJSON.c")
    Run-HostTest 'pixlite' @("$PSScriptRoot/test_pixlite_wire.c", "$PSScriptRoot/../../../../../core/pixlite_wire.c", "$cjsonSource/cJSON.c")
    Run-HostTest 'pixlite-colour' @("$PSScriptRoot/test_pixlite_colour.c", "$PSScriptRoot/../../../../../core/pixlite_wire.c", "$cjsonSource/cJSON.c")
    Run-HostTest 'pixlite-verify' @("$PSScriptRoot/test_pixlite_verify_host.c", "$PSScriptRoot/../../../../../core/pixlite_wire.c",
        "$PSScriptRoot/../main/panel_network.c", "$cjsonSource/cJSON.c")
    Run-HostTest 'pixlite-http' @("$PSScriptRoot/test_pixlite_verify_host.c", "$PSScriptRoot/../../../../../core/pixlite_wire.c",
        "$PSScriptRoot/../main/panel_network.c", "$cjsonSource/cJSON.c") @('http')
    Run-HostTest 'pixlite-native-ws' @("$PSScriptRoot/test_pixlite_verify_host.c", "$PSScriptRoot/../../../../../core/pixlite_wire.c",
        "$PSScriptRoot/../main/panel_network.c", "$cjsonSource/cJSON.c") @('native-ws')
    Run-HostTest 'profile-auth' @("$PSScriptRoot/test_profile_auth_host.c")
    Run-HostTest 'logo' @("$PSScriptRoot/test_logo_host.c", "$PSScriptRoot/../main/panel_logo_codec.c")
    Run-HostTest 'factory-reset' @("$PSScriptRoot/test_factory_reset_host.c")
    Run-HostTest 'profile-web' @("$PSScriptRoot/test_profile_web_host.c", "$PSScriptRoot/../main/panel_logo_codec.c", "$PSScriptRoot/../main/adar_control.c", "$PSScriptRoot/../main/panel_network_web.c", "$PSScriptRoot/../main/panel_identify.c", "$PSScriptRoot/../main/panel_services_policy.c", "$PSScriptRoot/../main/panel_network.c", "$PSScriptRoot/../../../../../core/pixlite_wire.c", "$PSScriptRoot/../../../../../core/adar_wire.c", "$cjsonSource/cJSON.c")
    Run-HostTest 'panel-identify' @("$PSScriptRoot/test_panel_identify.c", "$PSScriptRoot/../main/panel_identify.c")
    Run-HostTest 'services-policy' @("$PSScriptRoot/test_services_policy.c", "$PSScriptRoot/../main/panel_services_policy.c")
    Run-HostTest 'services-store' @("$PSScriptRoot/test_services_store_host.c", "$PSScriptRoot/../main/panel_services_policy.c")
    Run-HostTest 'panel-time' @("$PSScriptRoot/test_panel_time_host.c", "$PSScriptRoot/../main/panel_services_policy.c")
    Run-HostTest 'web-http' @("$PSScriptRoot/test_web_preview_host.c")
    Run-HostTest 'profile-identity' @("$PSScriptRoot/test_profile_identity_host.c", "$PSScriptRoot/../main/panel_network.c")
    Run-HostTest 'panel-network' @("$PSScriptRoot/test_panel_network.c", "$PSScriptRoot/../main/panel_network.c")
    Run-HostTest 'panel-network-web' @("$PSScriptRoot/test_panel_network_web.c",
        "$PSScriptRoot/../main/panel_network_web.c", "$PSScriptRoot/../main/panel_network.c")
    Run-HostTest 'panel-observer' @("$PSScriptRoot/test_panel_observer.c", "$PSScriptRoot/../main/panel_observer.c")
    Run-HostTest 'panel-network-store' @("$PSScriptRoot/test_panel_network_store.c", "$PSScriptRoot/../main/panel_network.c")
    Run-HostTest 'panel-network-ethernet' @("$PSScriptRoot/test_panel_network_eth.c", "$PSScriptRoot/../main/panel_network.c")
    $lwipSource = Join-Path (Split-Path -Parent (Split-Path -Parent $cjsonSource)) 'lwip/lwip'
    if (!(Test-Path -LiteralPath "$lwipSource/src/core/ipv4/acd.c")) { throw 'Pinned SDK lwIP source is required' }
    & $cc -I "$PSScriptRoot/lwip-host" -I "$lwipSource/src/include" -o "$build/lwip-acd.exe" `
        "$PSScriptRoot/test_lwip_acd.c" "$lwipSource/src/core/ipv4/acd.c"
    if ($LASTEXITCODE) { throw 'Pinned lwIP ACD fixture did not compile' }
    & "$build/lwip-acd.exe"
    if ($LASTEXITCODE) { throw 'Pinned lwIP ACD fixture failed' }
    Run-HostTest 'ota-boot' @("$PSScriptRoot/test_ota_boot_host.c")
    $appArguments = @()
    if ($UnsignedApp) { $appArguments += (Resolve-Path -LiteralPath $UnsignedApp).Path }
    Run-HostTest 'ota-release' @("$PSScriptRoot/test_ota_release_host.c") $appArguments
    Run-HostTest 'ota-stream' @("$PSScriptRoot/test_ota_stream_host.c")
} finally {
    Get-ChildItem -LiteralPath "$build/mbedtls" -File | Remove-Item
    Remove-Item -LiteralPath "$build/mbedtls"
    Remove-Item -LiteralPath "$build/lwip/sockets.h" -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath "$build/lwip/autoip.h" -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath "$build/lwip/dhcp.h" -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath "$build/lwip/netif.h" -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath "$build/lwip/acd.h" -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath "$build/lwip"
    Get-ChildItem -LiteralPath $build -File | Remove-Item
    Remove-Item -LiteralPath $build
}
