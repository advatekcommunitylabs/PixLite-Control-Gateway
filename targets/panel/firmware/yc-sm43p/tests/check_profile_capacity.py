"""Check the new flash map and pack actual C-produced synthetic profile records."""

import argparse
import base64
import csv
import hashlib
import importlib.metadata
import json
from pathlib import Path
import runpy
import subprocess
import sys


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--idf", type=Path, required=True)
    parser.add_argument("--records", type=Path, required=True)
    args = parser.parse_args()
    idf, records = args.idf.resolve(strict=True), args.records.resolve(strict=True)
    overlay = Path(__file__).resolve().parents[1]
    output = records / "packing"
    output.mkdir()
    table_tool = idf / "components/partition_table/gen_esp32part.py"
    nvs_tool = idf / "components/nvs_flash/nvs_partition_generator/nvs_partition_gen.py"
    reader = idf / "components/nvs_flash/nvs_partition_tool/nvs_tool.py"
    tools = [table_tool, nvs_tool, *(reader.parent / name for name in ("nvs_tool.py", "nvs_parser.py", "nvs_logger.py", "nvs_check.py"))]
    for tool in tools:
        original = subprocess.check_output(["git", "-C", str(idf), "show", "HEAD:" + tool.relative_to(idf).as_posix()])
        assert original.replace(b"\r\n", b"\n") == tool.read_bytes().replace(b"\r\n", b"\n"), tool.name

    def command(arguments: list[str], log: str) -> subprocess.CompletedProcess[str]:
        result = subprocess.run([sys.executable, "-B", *arguments], capture_output=True, text=True, timeout=30)
        with (output / log).open("x", encoding="utf-8") as destination:
            destination.write(result.stdout + result.stderr)
        return result

    tables = []
    api = runpy.run_path(str(table_tool))
    for name in ("partitions.provisioned.csv", "partitions.provisioned-v2.csv"):
        target = output / (name + ".bin")
        result = command([str(table_tool), "--offset", "0x8000", "--flash-size", "16MB", str(overlay / name), str(target)], name + ".txt")
        assert result.returncode == 0, result.stderr
        table = api["PartitionTable"].from_binary(target.read_bytes())
        table.verify_size_fits(16 * 1024 * 1024)
        tables.append(table)
    old, new = tables
    assert len(old) == 7 and len(new) == 8
    assert [row.to_binary() for row in old] == [row.to_binary() for row in new[:7]]
    assert (new[-1].name, new[-1].type, new[-1].subtype, new[-1].offset, new[-1].size) == ("panel_cfg", 1, 2, 0xF24000, 0x40000)
    assert not new[-1].readonly

    payloads = {}
    for schema, size in ((7, 8588), (8, 8604), (9, 8988), (10, 8988), (11, 12444), (12, 13184), (17, 63028)):
        path = (records / f"layout_v{schema}.bin").resolve(strict=True)
        assert path.parent == records and path.stat().st_size == size
        payload = path.read_bytes()
        assert int.from_bytes(payload[:4], "little") == schema
        payloads[f"layout_v{schema}"] = payload
    payloads["rewrite_v17"] = payloads["layout_v17"]
    fixture = output / "profiles.csv"
    with fixture.open("x", newline="", encoding="utf-8") as destination:
        writer = csv.writer(destination)
        writer.writerow(["key", "type", "encoding", "value"])
        writer.writerow(["advatek_profile", "namespace", "", ""])
        marker = output / "established.bin"
        marker.write_bytes(b"\x01")
        writer.writerow(["established", "file", "binary", str(marker)])
        for key in payloads:
            source = "layout_v17" if key == "rewrite_v17" else key
            writer.writerow([key, "file", "binary", str(records / (source + ".bin"))])
    payloads["established"] = b"\x01"
    small = command([str(nvs_tool), "generate", str(fixture), str(output / "original-size.bin"), "0x6000"], "original-size.txt")
    assert small.returncode != 0 and "insufficient" in (small.stdout + small.stderr).lower(), small.stdout + small.stderr
    packed = output / "profiles.bin"
    large = command([str(nvs_tool), "generate", str(fixture), str(packed), "0x40000"], "dedicated-size.txt")
    assert large.returncode == 0 and packed.stat().st_size == 0x40000, large.stdout + large.stderr
    decoded = command([str(reader), str(packed), "-f", "json", "-d", "minimal", "--color", "never"], "decoded.json")
    assert decoded.returncode == 0, decoded.stderr
    entries = json.loads(decoded.stdout)
    for key, payload in payloads.items():
        chunks = [row for row in entries if row["namespace"] == "advatek_profile" and row["key"] == key]
        assert chunks and all(row["encoding"] == "blob_data" for row in chunks)
        assert b"".join(base64.b64decode(row["data"], validate=True) for row in chunks) == payload, key
    result = {"physicalQualification": False, "existingPartitionsUnchanged": True,
        "newPartitionBytes": 0x40000, "originalSizeRefused": True, "sdkReaderRoundTrip": True,
        "generatorVersion": importlib.metadata.version("esp-idf-nvs-partition-gen"),
        "payloadBytes": {key: len(value) for key, value in payloads.items()},
        "toolSha256": {tool.relative_to(idf).as_posix(): hashlib.sha256(tool.read_bytes()).hexdigest() for tool in tools}}
    with (output / "result.json").open("x", encoding="utf-8") as destination:
        json.dump(result, destination, indent=2)
        destination.write("\n")
    print("Flash map preserved all seven previous partitions. The SDK generator and reader round-tripped maximum profile records plus replacement space.")


if __name__ == "__main__":
    main()
