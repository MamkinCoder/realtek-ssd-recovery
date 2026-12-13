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

The archived package was `RTS5766DL_BICS5_SANDISK_VC400622_SSDMP_3.3.0.0_20260206.7z`. Its SHA-256 was `afaa42ec854583110d57cb640e86c96ec077658e672a166f9228257a2045cc08`.

Our measured NAND ID was `45 3E 98 03 76 64 08 1E`. The bundled 512 GB presets we examined ended in `16`. Capacity alone was insufficient for selecting a profile.
