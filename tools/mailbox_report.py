import argparse
import hashlib
import json
from pathlib import Path

OFFSETS = (0x10, 0x18, 0x30, 0x38, 0x50, 0x58, 0x70, 0x78)
NAND_ID = bytes.fromhex("45 3E 98 03 76 64 08 1E")
REFERENCE = "79e54830edd16122098291989d30242b7b4ad5bc1466562497c5160e1cd863e6"


def report(data):
    if len(data) != 512:
        raise ValueError("expected exactly 512 bytes")
    ids = [data[i:i+8] for i in OFFSETS]
    return {
        "has_case_header": data[:4] == bytes.fromhex("00 64 04 00"),
        "matching_sbi5_slots": sum(item == NAND_ID for item in ids),
        "eight_equal_nonblank_slots": ids.count(ids[0]) == 8 and ids[0] not in (bytes(8), b"\xff"*8),
        "zero_tail_from_0x80": not any(data[128:]),
        "identical_to_saved_case": hashlib.sha256(data).hexdigest() == REFERENCE,
        "freshness": "unknown",
    }


def main():
    parser = argparse.ArgumentParser(description="Compare saved 512-byte SSDMP replies offline")
    parser.add_argument("files", nargs="+", type=Path)
    args = parser.parse_args()
    prior = None
    for i, path in enumerate(args.files, 1):
        if not path.is_file():
            parser.error(f"input {i} must be a regular file")
        try:
            with path.open("rb") as stream:
                data = stream.read(513)
            result = report(data)
        except (OSError, ValueError):
            parser.error(f"input {i} must be a readable 512-byte file")
        result["input_number"] = i
        result["same_as_previous"] = None if prior is None else data == prior
        print(json.dumps(result))
        prior = data


if __name__ == "__main__":
    main()
