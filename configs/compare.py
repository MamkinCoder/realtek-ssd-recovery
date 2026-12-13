import argparse
import configparser
import hashlib
from pathlib import Path

def main():
    parser = argparse.ArgumentParser(description="Compare a local 4096-byte profile with published experiment fields")
    parser.add_argument("trial", choices=["F-62", "F-66", "F-104", "F-130"])
    parser.add_argument("profile", type=Path)
    args = parser.parse_args()
    settings = configparser.ConfigParser()
    settings.read(Path(__file__).with_name(args.trial + ".ini"))
    size = settings.getint("case", "profile_bytes")
    if not args.profile.is_file() or args.profile.stat().st_size != size:
        parser.error(f"expected a regular file of {size} bytes")
    data = args.profile.read_bytes()
    if len(data) != size:
        parser.error("file size changed")
    mismatches = 0
    for key, value in settings["bytes"].items():
        actual = data[int(key, 16)]
        print(f"{key}  expected {value}  observed 0x{actual:02X}")
        mismatches += actual != int(value, 16)
    if settings.has_section("boot"):
        count = int.from_bytes(data[0xCE4:0xCE8], "little")
        expected = settings.getint("boot", "count_le32_at_0xCE4")
        print(f"count  expected {expected}  observed {count}")
        mismatches += count != expected
    exact = hashlib.sha256(data).hexdigest() == settings["case"]["reference_sha256"]
    print(f"Selected field differences = {mismatches}. Exact reference match = {exact}.")
    return int(bool(mismatches))

if __name__ == "__main__":
    raise SystemExit(main())
