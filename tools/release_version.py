"""Read the release tag from the same version constants as the companion."""
import argparse
import re
from pathlib import Path

HEADER = Path(__file__).resolve().parents[1] / "examples/companion_radio/MyMesh.h"


def versions():
    source = HEADER.read_text()
    def read(name):
        match = re.search(rf'^#define {name} "v?(\d+\.\d+\.\d+)"$', source, re.MULTILINE)
        if not match:
            raise ValueError(f"Missing or invalid {name} in {HEADER}")
        return match.group(1)

    return read("SERENITY_VERSION"), read("FIRMWARE_VERSION")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", help="reject tags that disagree with the firmware")
    args = parser.parse_args()
    tag = "v" + "-".join(versions())
    if args.check is not None and args.check != tag:
        parser.error(f"expected {tag}, got {args.check}")
    print(tag)
