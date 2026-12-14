# Realtek SSD Recovery

A repair notebook and diagnostic toolkit for a **512 GB ADATA SX6000PNP** with a Realtek NVMe controller. We brought one drive back from a missing PCIe link, changed two bytes in its NAND boot records and verified data after complete power loss.

**[Read the success story](success-story/README.md)** · [Owner prompts](success-story/prompts.md) · [Experiment notes](docs/experiments.md) · [Source archive](research/README.md)

> **If your files matter, stop before experimenting.** This project sacrificed the original data. Vendor commands can hang the controller, and the historical writer erases a NAND block. A matching model name or PCI ID alone cannot establish compatibility.

**Reliability update** — Two regions failed during migration after the boot repair. [See the 480 GB experiment and the later full-drive pass](docs/capacity.md). SMART stayed at 320 even during repeated read failures.

## Find your symptom

| What brought you here? | Start here |
|---|---|
| SSD missing from BIOS or Linux, empty NVMe list, 252 MiB RAW disk, JMicron Generic or REALTEK_RL6577 | [Triage by symptom and connection](docs/troubleshooting.md) |
| SSDMP shows Tag info path invalid, Generate Config, 0x1440, 0x0004 or 0xff02 | [Errors by stage and misleading green passes](docs/ssdmp-errors.md) |
| You have a Windows debug log, binary dump or config.bin | [Offline log, profile and mailbox tools](docs/offline-tools.md) |
| You need the exact RTS5766DL BiCS5 package or NAND compatibility notes | [Version, checksum and configuration](configs/README.md#package-identification) |
| You want the per-bank evidence or the Flash270 vs Flash304 differences | [Calibration measurements](docs/measurements.md) |
| The SSD is back. Can you trust it? | [Verification checklist and limits](docs/verification.md) |

**Already have logs?** Try these examples on our published traces before opening your own files.

```sh
python3 tools/log_report.py logs/F-32-rx.txt
python3 tools/log_report.py logs/F-66-rx.txt
```

[Report a different drive or result](.github/ISSUE_TEMPLATE/drive-report.md). Do not share raw dumps or serial numbers.

## Start with identification

These commands read operating-system inventory. They send no vendor commands.

**Linux** with Python 3

```sh
python3 tools/linux/inventory.py
lsblk -b -o NAME,MODEL,SIZE,TYPE,MOUNTPOINTS
```

**Windows** in PowerShell

```powershell
.\tools\windows\inventory.ps1
```

| What you see | What it meant on our drive |
|---|---|
| No matching PCI device | Check the upstream PCIe link and slot. Software cannot talk to a missing endpoint. |
| `10ec:5765`, model `Controller`, firmware `10000000` | Service mode. The controller responded without exposing usable storage. |
| `Realtek_nvme`, firmware `VC400622`, 512,110,190,592 bytes | Our repaired drive. We also verified the physical slot, serial, disk roles and data persistence. |

The device number changed between cold boots. Never select a drive by copying a device name from a log. The ROM bridge was removed with mains disconnected before normal boot testing.

## Verify the evidence offline

With Python 3.10+, Make and a C11 compiler, run from the repository root.

```sh
make check
```

This runs a simulated C diagnostic, synthetic Linux inventory tests and a replay of the saved controller report. It checks every page status and compares the five sets of saved hashes. No root privileges or SSD required. For just the evidence checks, run `python3 tools/verify.py`.

| Evidence | Result |
|---|---|
| [Feature and timing sweep](logs/combined.csv) | 1,101 observations returned detail E1 |
| [RX calibration](success-story/evidence/calibration.csv) | 533 MHz C3 had 20/20 positive windows |
| [Writer record](success-story/evidence/writer.txt) | 448/448 pages verified |
| [Independent reader](logs/independent-read.txt) | 8,192/8,192 bytes matched in ECC mode 5 |
| [Cold-boot retention](success-story/evidence/retention.csv) | 5/5 SHA-256 matches after PSU power loss |

## Explore the tools

[Find the SSDMP package, verify its checksum and check compatibility](configs/README.md#package-identification). The [reference settings](configs/README.md) cover three calibration inputs and the final boot profile.

- [Linux probes](tools/linux/README.md) include C readers for the completion ledger, boot-record capture, bank map, timings and controller context.
- [Controller diagnostics](firmware/diagnostics/) include C fixtures and MIPS assembly. [Sweep 607](firmware/sweep/) includes the on-controller loop and report decoder.
- [Research sources](research/README.md) document how the record reader and writer were built. They depend on the exact hardware and local inputs.
- [Trial index](logs/trial-index.csv) lists observed markers from the final investigation, including inconclusive attempts.

This is a curated public archive. Raw device dumps, proprietary packages, machine-specific automation, credentials and private host logs are excluded. There is no universal flashing command. Even drives sold under the same name can use different NAND. The successful test sampled five locations and left a Linux namespace identifier warning unresolved.
