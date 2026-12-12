#!/usr/bin/env python3

import struct
import sys
from pathlib import Path


def main() -> None:
    if len(sys.argv) != 2:
        raise SystemExit(f"Usage: {sys.argv[0]} <zImage>")

    image_path = Path(sys.argv[1])
    image = bytearray(image_path.read_bytes())
    if len(image) < 0x30 or image[0x24:0x28] != bytes.fromhex("18 28 6f 01"):
        raise SystemExit(f"{image_path}: not a supported ARM zImage header")

    struct.pack_into("<I", image, 0x2C, len(image))
    image_path.write_bytes(image)


if __name__ == "__main__":
    main()
