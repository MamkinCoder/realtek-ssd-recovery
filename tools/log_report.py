import argparse
from collections import Counter
import json
from pathlib import Path
import re

EVENTS = {
    "tag_path": r"tag info path invalid",
    "nand_config_mismatch": r"(?:nandtype.*mismatch|config mismatch)",
    "generate_config": r"generate config",
    "clear_tag": r"clear dl tag",
    "otp_step": r"write setting to otp",
    "init": r"llf\s+init",
    "format": r"do\s+llf",
    "drive_setup": r"set odt drive diff fail",
    "feature": r"set[_ ]?feature.*fail|fail.*set[_ ]?feature",
    "autok": r"auto-calibration start",
    "timeout": r"time[ -]?out|timed out",
    "namespace": r"ignoring bogus namespace identifiers",
}
MATCHERS = [(key, re.compile(value, re.I)) for key, value in EVENTS.items()]


def summarize(text):
    events = []
    counts = Counter()
    for number, line in enumerate(text.splitlines(), 1):
        kinds = [key for key, pattern in MATCHERS if pattern.search(line)]
        if not kinds:
            continue
        step = re.search(r"\bstep\s+(\d{1,3})\b", line, re.I)
        code = re.search(r"(?:errorcode\s*[:=]\s*|fail\s*\(set_feature\),\s*|return\s+)0x([a-f0-9]{4,8})\b", line, re.I)
        outcome = re.search(r"\b(fail(?:ed|ure)?|pass(?:ed)?)\b", line, re.I)
        counts.update(kinds)
        events.append(dict(line=number, events=kinds,
                           step=int(step[1]) if step else None,
                           code=f"0x{int(code[1],16):04X}" if code else None,
                           outcome=outcome[1].lower() if outcome else None))
    return dict(counts=dict(counts), events=events)


def main():
    parser = argparse.ArgumentParser(description="Find case-specific log markers in a local text log")
    parser.add_argument("file", type=Path)
    path = parser.parse_args().file
    if not path.is_file():
        parser.error("expected a regular file")
    data = path.read_bytes()
    encoding = "utf-16" if data.startswith((b"\xff\xfe", b"\xfe\xff")) else "utf-8-sig"
    text = data.decode(encoding, errors="replace")
    if "\x00" in text:
        parser.error("binary data or unsupported encoding, use a text export")
    print(json.dumps(summarize(text), indent=2))


if __name__ == "__main__":
    main()
