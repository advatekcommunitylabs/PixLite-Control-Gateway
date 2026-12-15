"""Compare the ESP32 archives in a Gateway link map to the reviewed IDF package.

This is an offline provenance check. It does not establish distribution rights.
Run it once per final application map, before switching PlatformIO environments.
"""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import tempfile

# Paths relative to framework-espidf/components in the pinned Espressif SDK.
FAMILIES = {
    "esp_wifi/lib/esp32": ("core", "espnow", "mesh", "net80211", "pp", "smartconfig"),
    "esp_coex/lib/esp32": ("coexist",),
    "esp_phy/lib/esp32": ("phy", "rtc"),
    "bt/controller/lib_esp32/esp32": ("btdm_app",),
    "xtensa/esp32": ("xt_hal",),
}


def linked(map_text):
    # Ignore discarded inputs, LOAD directives, debug metadata and cross references.
    # These address ranges apply to the pinned classic ESP32 board only.
    _, boundary, memory = map_text.partition("Linker script and memory map")
    if not boundary:
        raise ValueError("Expected a GNU ESP32 link map")
    result = set()
    for line in memory.split("Cross Reference Table", 1)[0].splitlines():
        entry = re.search(r"\b0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(.+?\.a)\(", line)
        if entry and 0x3F000000 <= int(entry[1], 16) < 0x41000000 and int(entry[2], 16):
            result.add(entry[3].replace("\\", "/"))
    if not result:
        raise ValueError("No allocated ESP32 archive sections found")
    return result


def audit(link_map, packages):
    members = linked(link_map.read_text(encoding="utf-8", errors="replace"))
    idf = packages / "framework-espidf/components"
    libs = packages / "framework-arduinoespressif32/tools/esp32-arduino-libs"
    tool = packages / "toolchain-xtensa-esp-elf/bin/xtensa-esp-elf-objcopy"
    if not tool.is_file():
        tool = tool.with_suffix(".exe")
    checked = 0
    with tempfile.TemporaryDirectory() as tmp:
        stripped = Path(tmp) / "comparison.a"
        for folder, archives in FAMILIES.items():
            for name in archives:
                filename = f"lib{name}.a"
                inputs = [Path(path) for path in members if Path(path).name == filename]
                for source in inputs:
                    original = idf / folder / filename
                    # Safeboot uses the single-core esp32u build of the Arduino SDK.
                    locations = {(libs / chip / sub / filename).resolve()
                                 for chip in ("esp32", "esp32u") for sub in ("lib", "ld")}
                    if not source.is_absolute() or source.resolve() not in locations:
                        raise ValueError(f"Unreviewed library location for {filename}")
                    # The Arduino package removes debugging information from the
                    # IDF archives. Compare a temporary copy without touching either SDK.
                    if source.read_bytes() != original.read_bytes():
                        subprocess.run([tool, "-g", original, stripped], check=True)
                        if stripped.read_bytes() != source.read_bytes():
                            raise ValueError(f"SDK archive mismatch for {filename}")
                    checked += 1
                    print(filename, hashlib.sha256(source.read_bytes()).hexdigest())
    if not checked:
        raise ValueError("No recognised SDK archives in this map. Review the build layout.")
    print(f"{checked} matching archives from the reviewed families. Check other dependencies separately.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("map", type=Path)
    parser.add_argument("--packages", type=Path, default=Path.home() / ".platformio/packages")
    args = parser.parse_args()
    audit(args.map, args.packages)
