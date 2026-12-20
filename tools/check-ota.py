"""Fail a release build if either OTA slot cannot hold its own firmware."""
import os
import struct
import sys
from pathlib import Path


def check(build):
    folder = Path(".pio/build") / build
    image = (folder / "firmware.bin").read_bytes()
    if image[:1] != b"\xe9" or build.encode() + b"\0" not in image:
        raise SystemExit(f"{build}: missing ESP application or exact build identifier")
    table = (folder / "partitions.bin").read_bytes()
    slots = {}
    for pos in range(0, len(table) - 31, 32):
        magic, kind, subtype, offset, size = struct.unpack_from("<HBBII", table, pos)
        if magic != 0x50AA:
            break
        if kind == 0 and subtype in (0x10, 0x11):
            slots[subtype] = size
    if len(slots) != 2 or len(image) > min(slots.values()):
        raise SystemExit(f"{build}: image of {len(image)} bytes requires two OTA slots, found {slots}")
    spare = min(slots.values()) - len(image)
    if os.getenv("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as summary:
            summary.write(f"| Target | Firmware bytes | Smaller OTA slot | Free bytes |\n"
                          f"|---|---:|---:|---:|\n| {build} | {len(image):,} | {min(slots.values()):,} | {spare:,} |\n")
        if spare < 16384:
            print(f"::warning::{build} has only {spare:,} bytes free per OTA slot")
    print(f"{build}: {len(image)} bytes, {min(slots.values()) - len(image)} bytes free per OTA slot")


if __name__ == "__main__":
    for name in sys.argv[1:]:
        check(name)
