# SSDMP experiment settings

These INIs are project-authored reference files for [compare.py](compare.py). **Do not import them into SSDMP.** They contain selected measured fields, without the original drive serial, device-specific tables or vendor binaries.

| File | Profile | Role |
|---|---|---|
| [F-62.ini](F-62.ini) | 400 MHz C3 | Temporary input, 4/20 positive receive windows |
| [F-66.ini](F-66.ini) | 533 MHz C3 | Temporary input, 20/20 positive windows |
| [F-104.ini](F-104.ini) | 533 MHz C5 | Temporary input, 20/20 positive windows |
| [F-130.ini](F-130.ini) | 533 MHz C3 | Final boot record, verified after PSU power loss |

The temporary inputs used a separate diagnostic RAM change. The final boot record kept drive value 2 and count 1662. Only the ZQ flag changed in both stored copies during the last repair. See [the full story](../success-story/README.md).

## Compare an existing local profile

Run from the repository root with a 4,096-byte file you already have. The script opens regular files for reading only. It never writes a profile or accesses an SSD directly.

```sh
python3 configs/compare.py F-66 path/to/before-init-profile.bin
```

Exit 0 means the selected fields match, 1 means they differ and 2 means invalid input. The separate exact match compares SHA-256 over all 4,096 bytes. Device-specific differences are expected. Neither check proves compatibility. For F-130 the reference is the first 4,096 bytes of page 0, not the whole block or an SSDMP input.

| Profile byte | Meaning in this case |
|---|---|
| 0x764 | Clock mode, 0x0F for 400 MHz or 0x10 for 533 MHz |
| 0x7DE | AutoK setting |
| 0x7DF | ZQ_K_EN |
| 0x7ED | NAND drive setting |
| 0x834 | DQS termination |
| 0x848 | DQ termination |

## Package identification

[Original ITHO catalog entry](https://flash.itho.cn/MPTool/Realtek/RTS5766/RTS5766DL_BICS5_SANDISK_VC400622_SSDMP_3_3_0_0_20260206--62d7352ebec15c63) · SSDMP **3.3.0.0** · firmware **VC400622** · package date **2026-02-06**

The catalog is a third-party listing. If the link is unavailable, search for the full filename. The tool and firmware are not bundled here.

```text
RTS5766DL_BICS5_SANDISK_VC400622_SSDMP_3.3.0.0_20260206.7z
```

SHA-256 of the original compressed archive

```text
afaa42ec854583110d57cb640e86c96ec077658e672a166f9228257a2045cc08
```

Before extracting, run one of these commands in the download directory. Compare all 64 hexadecimal characters, ignoring case. A match identifies the bytes we tested. It does not establish hardware compatibility or publisher authenticity.

**PowerShell**

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\RTS5766DL_BICS5_SANDISK_VC400622_SSDMP_3.3.0.0_20260206.7z
```

**Linux**

```sh
sha256sum RTS5766DL_BICS5_SANDISK_VC400622_SSDMP_3.3.0.0_20260206.7z
```

## Check compatibility and save a configuration

**If you need the data, stop here.** SSDMP is a manufacturing tool. Starting a production run can erase the drive. The steps below stop at configuration review.

1. Identify the target by physical slot, model and serial. Our ADATA SX6000PNP reported PCI ID `10ec:5765`. The archive name says RTS5766DL. Neither identifier alone establishes the NAND type.
2. On the isolated test drive, use **Auto Detect** and save the result as a new INI. Keep the original presets unchanged. Our detection reported `SDUNEIAMA-064GCE` (`SBI5`), four channels, two chip enables, two planes and 512 GB.
3. Match all eight NAND ID bytes against `nand_support_list.ini`. Our ID was `45 3E 98 03 76 64 08 1E`. The bundled 512 GB presets we examined ended in `16`. Stop on a mismatch. Do not edit an ID to force a match.
4. Check `timing_driving.ini` for the detected vendor number. For `0x04165014` at `FR_CLK_MODE=16`, we found `Flash270` with `PackageCount=2` and `Flash271` with `PackageCount=4`. Auto Detect produced termination values matching the latter even though we saw two packages. We could not independently confirm how SSDMP interprets that field.
5. If you already have an extracted 4,096-byte binary profile, use the [offline comparison](#compare-an-existing-local-profile) above. A saved text INI cannot be compared as a binary profile.

The older SSV5 package detected our NAND but failed at Generate Config with a NAND type mismatch. The VC400622 package also encountered LLF Init failures. The [successful repair](../success-story/README.md) required separate controller diagnostics and a targeted boot-record change. We have no verified SSDMP-only repair procedure.

## Timing comparisons

The [nine differing fields](timing-differences.csv) and [nineteen changed bytes](timing-bytes.csv) describe the two C3 timing profiles in the same column order, 533 MHz followed by 400 MHz. The settings are measurements, not generic presets. [Why more than the clock changed](../docs/measurements.md)

For a binary Windows log with interleaved profile copies, use [the offline profile reader](../docs/offline-tools.md) before comparing individual fields.
