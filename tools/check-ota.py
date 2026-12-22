"""Fail a release build if either OTA slot cannot hold its own firmware."""
import os
import struct
import sys
from pathlib import Path


# Each published identifier must continue to match the installed flash layout.
# Values are the OTA slot size and filesystem size, in bytes.
LAYOUTS = {
    "Station_G3_ESP32_companion_radio_web": (0x140000, 0x160000),
    "LilyGo_TBeam_1W_companion_radio_web": (0x330000, 0x180000),
    "Station_G3_ESP32_16MB_companion_radio_web": (0x640000, 0x360000),
    "LilyGo_TBeam_1W_16MB_companion_radio_web": (0x640000, 0x360000),
}


def check(build):
    folder = Path(".pio/build") / build
    image = (folder / "firmware.bin").read_bytes()
    if len(image) < 4 or image[:1] != b"\xe9" or build.encode() + b"\0" not in image:
        raise SystemExit(f"{build}: missing ESP application or exact build identifier")
    table = (folder / "partitions.bin").read_bytes()
    # ESP image header byte 3 encodes flash capacity in its high nibble.
    flash = (1 << (image[3] >> 4)) * 1024 * 1024
    ranges = []
    slots = {}
    filesystem = None
    for pos in range(0, len(table) - 31, 32):
        magic, kind, subtype, offset, size = struct.unpack_from("<HBBII", table, pos)
        if magic != 0x50AA:
            break
        end = offset + size
        if not size or end > flash or any(offset < hi and end > lo for lo, hi in ranges):
            raise SystemExit(f"{build}: overlapping, empty or out-of-flash partition at {offset:#x}")
        ranges.append((offset, end))
        if kind == 0 and subtype in (0x10, 0x11):
            if subtype in slots:
                raise SystemExit(f"{build}: duplicate OTA slot {subtype:#x}")
            slots[subtype] = (offset, size)
        elif kind == 1 and subtype == 0x82:
            filesystem = (offset, size)
    if build in LAYOUTS:
        slot, fs = LAYOUTS[build]
        expected = {0x10: (0x10000, slot), 0x11: (0x10000 + slot, slot)}
        if slots != expected or filesystem != (0x10000 + 2 * slot, fs):
            raise SystemExit(f"{build}: incompatible OTA or filesystem layout")
    slot_sizes = [size for _, size in slots.values()]
    if len(slots) != 2 or len(image) > min(slot_sizes):
        raise SystemExit(f"{build}: image of {len(image)} bytes requires two OTA slots, found {slots}")
    spare = min(slot_sizes) - len(image)
    if os.getenv("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as summary:
            summary.write(f"| Target | Firmware bytes | Smaller OTA slot | Free bytes |\n"
                          f"|---|---:|---:|---:|\n| {build} | {len(image):,} | {min(slot_sizes):,} | {spare:,} |\n")
        if spare < 16384:
            print(f"::warning::{build} has only {spare:,} bytes free per OTA slot")
    print(f"{build}: {len(image)} bytes, {spare} bytes free per OTA slot")


if __name__ == "__main__":
    for name in sys.argv[1:]:
        check(name)
