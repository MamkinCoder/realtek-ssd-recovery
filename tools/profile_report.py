import argparse
import json
from pathlib import Path
import zlib

FIELDS = {
    0x764: "clock_mode",
    0x7DC: "fc_diff_enable",
    0x7DE: "autok",
    0x7DF: "zq_k_en",
    0x7ED: "nand_drive",
    0x834: "dqs_odt",
    0x838: "nand_odt",
    0x83C: "nand_vref_enable",
    0x848: "dq_odt",
}


def profile(data):
    if len(data) == 4096:
        source = "standalone"
        block = data
    elif len(data) >= 0x8A00 and data[0x6A00:0x6A08] == b"RTSANSSD":
        copies = [
            b"".join(data[i:i+512] for i in range(base, base+8192, 1024))
            for base in (0x6A00, 0x6C00)
        ]
        if copies[0] != copies[1]:
            raise ValueError("the two interleaved copies disagree")
        source = "paired Windows capture"
        block = copies[0]
    else:
        raise ValueError("unrecognized layout or incomplete capture")
    if block[:8] != b"RTSANSSD":
        raise ValueError("missing RTSANSSD signature")
    fields = {name: f"0x{block[offset]:02X}" for offset, name in FIELDS.items()}
    word = int.from_bytes(block[252:256], "little")
    return {
        "source": source,
        "clock_mhz_in_this_case": {15: 400, 16: 533}.get(block[0x764]),
        "fields": fields,
        "matches_observed_windows_crc_relation": (word ^ zlib.crc32(block[256:])) == 0xE71CB5E2,
    }


def main():
    parser = argparse.ArgumentParser(description="Summarize selected fields without printing serials, paths or raw data")
    parser.add_argument("file", type=Path)
    path = parser.parse_args().file
    if not path.is_file():
        parser.error("expected a regular file")
    try:
        with path.open("rb") as f:
            report = profile(f.read(0x8A00))
    except (ValueError, OSError) as exc:
        parser.error(str(exc) if isinstance(exc, ValueError) else "could not read input")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
