# Inspect the files you already have

All commands here run from the repository root with Python 3.10+ and use local files only. No SSDMP installation, administrator privileges or connected SSD are required. Keep originals outside the checkout. Use a copy for analysis.

## 1. Find the failure stage in a text log

```sh
python3 tools/log_report.py logs/F-32-rx.txt
python3 tools/log_report.py logs/F-66-rx.txt
```

Try your own exported text file in place of the sample. The tool accepts UTF-8 and BOM-marked UTF-16. It prints event counts and a chronological list with source line numbers. Look at those lines in your original log. It deliberately omits free text, drive names and paths.

For example, the following illustrative input contains two different stages.

```text
Step 17 -- Llf Init -> Fail -- ErrorCode: 0x1440
Do LLF Flash fail(SET_FEATURE), 0xff02
```

The first event is an Init failure. The second matches both format and feature markers. The tool doesn't try to infer that they belong to the same run. Counts are matching lines, not unique operations. A null value means the parser couldn't extract that field on that line. An empty list means no known markers matched. It doesn't mean success.

If the log contains many attempts, separate them by run boundaries **before** drawing conclusions. A device ID from one attempt and an error from another are a misleading pair. [Look up the observed errors](ssdmp-errors.md).

## 2. Inspect a binary configuration without printing its serial

```sh
python3 tools/profile_report.py path/to/config.bin
python3 tools/profile_report.py path/to/controller-dump.log
```

The second example is for a **binary** capture, even though its extension is .log. Our format used two interleaved copies. The first 512-byte chunks start at file offsets `0x6A00` and `0x6C00`. Each copy advances by 1,024 bytes per chunk for eight chunks. The tool requires both 4,096-byte copies to agree and start with `RTSANSSD`. It also accepts a standalone 4,096-byte profile with this signature.

| Result | Interpretation |
|---|---|
| Unrecognized layout or incomplete capture | The file does not match these two layouts. Preserve it unchanged. |
| Copies disagree | The tool refuses to pick a winner. Check for truncation and verify the source format. |
| Unknown clock | The byte didn't match the two clock modes measured here. |
| Windows CRC relation is false | The stored word doesn't match our observation for Windows inputs. This alone doesn't establish corruption. |

In our collection, 21 of 48 distinct logs had the paired layout. Twenty used clock mode 16 and one used mode 15. All 21 yielded the same value for this expression, using a little-endian word at offset 252 and a half-open byte slice.

```python
int.from_bytes(profile[252:256], "little") ^ zlib.crc32(profile[256:4096]) == 0xE71CB5E2
```

This is an empirical consistency check. It was false on all three published temporary experiment inputs and the final page-zero profile. Do not repair a checksum based on this observation. Do not apply it to unrelated controllers or use it to qualify a firmware image.

## Check a saved 512-byte reply

```sh
python3 tools/mailbox_report.py first/Dut0_LlfResp.dat second/Dut0_LlfResp.dat
```

One file is enough to check the shape. Two or more files also compare each response with the previous one. The tool checks the observed header, eight ID slots, the zero tail and an exact SHA-256 reference. It never outputs the contents. A different NAND device can have eight identical IDs and zero matching SBI5 slots.

The reference hash from two separate sessions is `79e54830edd16122098291989d30242b7b4ad5bc1466562497c5160e1cd863e6`. The eight offsets are 10, 18, 30, 38, 50, 58, 70 and 78 in hexadecimal. Freshness always remains unknown from these bytes alone. [Why the same reply can mislead](ssdmp-errors.md#why-we-stopped-trusting-0004).

## 3. Compare a profile with one trial

```sh
python3 configs/compare.py F-66 path/to/config.bin
```

This compares selected fields and separately checks the complete file hash against one reference. A different serial can change the whole-file hash. The [reference files](../configs/README.md) are human-readable summaries, not SSDMP presets.

## 4. Replay the published results

```sh
python3 tools/verify.py
```

For the C diagnostic fixture, inventory tests and reporting tests as well, run `make check`. All work occurs locally. The controller report and writer ledger came from real tests. The program checks those saved observations. It cannot certify another disk.

## Before posting output

Check what you share. Remove personal identifiers, user and computer names, serials, QR codes, volume names, IP addresses and file paths from screenshots and text. Do not attach raw dumps, NAND pages, SPI images or whole archives. The [issue form](../.github/ISSUE_TEMPLATE/drive-report.md) asks for only the information needed to compare stages.
