"""Apply the wired Advatek overlay to a fresh checkout of the pinned Portworld SDK."""

import argparse
from pathlib import Path
import subprocess
import sys


SDK_COMMIT = "c185ad79636da9c041f95e51bf328103464465b2"
OVERLAY = Path(__file__).resolve().parent
CORE = OVERLAY.parents[3] / "core"
sys.path.insert(0, str(CORE))
from board_sources import board_sources

APP_FILES = (
    "lvgl_pool.h", "panel_memory.h", "panel_caption.h", "panel_read_failure.h", "panel_readback.h", "panel_spacing.h", "panel_ipv4_ui.h",
    "CMakeLists.txt", "adar_control.c", "adar_control.h", "adar_policy_store.c", "adar_policy_store.h", "adar_discovery.c", "adar_discovery.h", "adar_panel_reply.c",
    "adar_panel_reply.h", "adar_responder.c", "adar_responder.h",
    "embed_web_assets.py", "main.c", "ota_boot.c", "ota_boot.h", "ota_release.c", "ota_release.h",
    "ota_stream.c", "ota_stream.h", "ota_slot.c", "ota_slot.h",
    "panel_profile.c", "panel_profile.h", "panel_group_playback.h", "panel_colour_ui.c", "panel_colour_ui.h", "panel_display_name.h",
    "panel_network.c", "panel_network.h", "panel_network_web.c", "panel_network_web.h", "panel_observer.c", "panel_observer.h",
    "panel_factory_reset.c", "panel_factory_reset.h",
    "panel_logo.c", "panel_logo.h", "panel_accent.h", "panel_i18n.c", "panel_i18n.h", "panel_keyboard.h", "panel_identify.c", "panel_identify.h",
    "panel_screensaver.c", "panel_screensaver.h", "labs_screensaver.rgb565", "labs_screensaver.webp",
    "panel_services.c", "panel_services.h", "panel_services_policy.c", "panel_services_ui.c", "panel_services_ui.h", "panel_time.c",
    "panel_osc.c", "panel_osc.h", "panel_wifi_bench.c",
    "fonts/panel_latin_12.c", "fonts/panel_latin_14.c", "fonts/panel_latin_16.c", "fonts/panel_latin_18.c", "fonts/panel_latin_20.c", "fonts/panel_latin_26.c", "fonts/OFL.txt", "panel_logo_codec.c",
    "panel_network_store.c", "panel_network_store.h", "panel_network_eth.c", "panel_network_eth.h",
    "pixlite_verify.c", "pixlite_verify.h",
    "profile.html", "profile.js", "profile_auth.c",
    "profile_auth.h", "profile_identity.c", "profile_identity.h", "profile_web.c",
    "profile_web.h", "provision_profile.py",
    "web_preview.c", "web_preview.h",
)


def git(sdk: Path, *args: str) -> str:
    return subprocess.check_output(("git", "-C", str(sdk), *args), text=True).strip()


def replace(text: str, before: str, after: str) -> str:
    if text.count(before) != 1:
        raise ValueError(f"Expected exactly one SDK source anchor: {before.splitlines()[0]!r}")
    return text.replace(before, after)


def remove_between(text: str, first: str, last: str) -> str:
    if text.count(first) != 1:
        raise ValueError(f"Expected exactly one SDK source anchor: {first!r}")
    start = text.index(first)
    stop = text.index(last, start) + len(last)
    return text[:start] + text[stop:]


def project(text: str) -> str:
    defaults = '    "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults"\n'
    text = replace(text, defaults, defaults + '    "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.display-touch.defaults"\n')
    text = replace(text, "project(lvgl_customer_sdk)", "set(COMPONENTS main)\nproject(advatek_yc_sm43p)")
    return replace(text, "\nspiffs_create_partition_image(storage spiffs_image FLASH_IN_PROJECT)\n", "")


def board_component(text: str) -> str:
    # The standalone BSP needs none of the Hub UI or cloud components.
    text = remove_between(text, "# Open-source board BSP:", "\n\n")
    text = remove_between(text, "    PRIV_INCLUDE_DIRS\n", '        "${CUSTOMER_SDK_ROOT}/main/app"\n')
    dependencies = ("esp_driver_spi", "esp_eth", "esp_event", "esp_netif", "espressif__ch390")
    for dependency in (*dependencies, "cloud_wifi"):
        text = replace(text, f"        {dependency}\n", "")
    private = "    PRIV_REQUIRES\n" + "".join(f"        {dependency}\n" for dependency in dependencies)
    return replace(text, "        esp_mm\n", "        esp_mm\n" + private)


def ethernet(text: str) -> str:
    text = replace(text, "#include <stdio.h>\n", "#include <stdio.h>\n#include <stdatomic.h>\n")
    for include in ("ui_runtime.h", "wifi_bemfa_client.h", "app_features.h"):
        text = replace(text, f'#include "{include}"\n', "")
    text = replace(text, "static bool s_eth_link_up", "static atomic_bool s_eth_link_up")
    text = remove_between(text, "    uint8_t mac[6] = {0};", "#endif\n")
    # The default Ethernet netif starts its own DHCP client.
    text = replace(text, "        if (s_eth_netif != NULL) {\n"
        "            (void)esp_netif_dhcpc_stop(s_eth_netif);\n"
        "            (void)esp_netif_dhcpc_start(s_eth_netif);\n        }\n", "")
    return replace(text, "        if (s_eth_netif != NULL) {\n"
        "            (void)esp_netif_dhcpc_start(s_eth_netif);\n        }\n", "")


def io_expander(text: str) -> str:
    return replace(text, "BOARD_IO_EXP_CH390_RST |\n"
        "                       board_exp_pin_from_cfg(CONFIG_BOARD_GPIO_OUT_EXPANDER_PIN);",
        "BOARD_IO_EXP_CH390_RST;")


def prepare(sdk: Path) -> None:
    if Path(git(sdk, "rev-parse", "--show-toplevel")).resolve() != sdk:
        raise ValueError("Supply the root of a dedicated SDK checkout")
    if git(sdk, "rev-parse", "HEAD") != SDK_COMMIT or git(sdk, "status", "--porcelain"):
        raise ValueError(f"Use a clean SDK checkout at {SDK_COMMIT}")
    for path in ("build", "sdkconfig", "managed_components", "main/profile_credentials.h"):
        if (sdk / path).exists():
            raise ValueError(f"SDK checkout already contains local build inputs: {path}")

    bsp = "components/board_bsp"
    edits = {
        "CMakeLists.txt": project,
        f"{bsp}/CMakeLists.txt": board_component,
        f"{bsp}/src/board_ethernet_ch390.c": ethernet,
        f"{bsp}/src/board_io_expander.c": io_expander,
        f"{bsp}/include/board_ethernet_ch390.h": lambda text: replace(
            text, "Call after wifi_management_foundation_init() (needs esp_netif + default loop).",
            "Call after initializing esp_netif, the default event loop and the board I/O."),
    }
    updates = {
        path: edit((sdk / path).read_text(encoding="utf-8")).encode("utf-8")
        for path, edit in edits.items()
    }
    for path in ("partitions.provisioned.csv", "partitions.provisioned-v2.csv", "sdkconfig.display-touch.defaults", *(f"main/{name}" for name in APP_FILES)):
        updates[path] = (OVERLAY / path).read_bytes()
    # Stage the selected modules beside the panel application. The vendor
    # checkout must compile independently of its location on disk.
    shared_files = board_sources("portworld-yc-sm43p-395hsd", "panel")
    for file in shared_files:
        destination = f"main/{file.name}"
        if destination in updates:
            raise ValueError(f"Shared source collides with panel overlay: {destination}")
        updates[destination] = file.read_bytes()
    source_list = "".join(f'    "{file.name}"\n' for file in shared_files if file.suffix == ".c")
    updates["main/advatek_shared_sources.cmake"] = (
        "# Generated from the selected Gateway board modules.\n"
        f"set(ADVATEK_SHARED_SOURCES\n{source_list})\n"
    ).encode("ascii")
    for path, data in updates.items():
        (sdk / path).parent.mkdir(parents=True, exist_ok=True)
        (sdk / path).write_bytes(data)
    print("Prepared the wired SDK overlay. Configure ESP-IDF with private identity and verified web assets.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path, help="fresh local Portworld SDK checkout")
    prepare(parser.parse_args().sdk.resolve(strict=True))
