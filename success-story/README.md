# The SSD that came back as Realtek_nvme

**ADATA SX6000PNP · 512 GB · November 30 – December 14, 2026**

On the first successful boot, Linux called the repaired SSD `nvme0n1`. After we cut power, it came back as `nvme1n1`. The system drive had taken its old name. We'd planned for that, so our verifier followed the PCIe slot and checked the serial instead of trusting the number.

At five locations spread across the drive, **every SHA-256 matched**.

This is the story of how the owner and Codex got there. [Read the owner's prompts](prompts.md) or [jump to the evidence](#5-what-survived).

## 1. We had a controller but no disk

With the ROM pads bridged, the Realtek controller appeared as PCI ID `10ec:5765`, model `Controller`, firmware `10000000`. It could accept service commands. With the bridge removed, the upstream PCIe link dropped to zero lanes. There was no normal NVMe disk to format.

The owner wanted to reuse the hardware and accepted losing all data. We used a separate system disk, native M.2, a Linux test host and a second machine to keep our evidence. If you need the files on your drive, stop here. Rebuilding the boot block can destroy the information needed to recover them.

## 2. A thousand attempts gave us one answer

The owner wanted to write our own firmware and try settings in bulk. We put a diagnostic loop on the controller. It changed feature order, drive strength, feature 02 and two delays. The controller saved results in RAM so a host timeout wouldn't automatically erase the evidence.

[All 1,000 trials in B-03](evidence/sweep.csv) returned status 1 and detail 225 (`0xE1`). The [combined log](../logs/combined.csv) has 1,101 observations across three runs. No winning combination. That made another timing sweep a poor next bet.

A separate instrumented run, T-20, saw clean status on all eight banks before F9 and the same failure at F9. An earlier normal-boot trace had also reached the ZQ error path. We still didn't know why the electrical calibration failed.

## 3. “what is calibration can we ignore it”

That question changed the experiment. ZQ calibration tunes the electrical drive and termination settings of the NAND interface. The controller also has a separate receive-timing calibration. We wanted to see how far startup could get with only the ZQ path disabled.

In a temporary profile we changed `ZQ_K_EN` from `C1` to `00`. The original failure gave way to a [bank 0 feature 10 failure](../logs/F-32-rx.txt). The receive routine treated drive value 4 as an index, producing 10. Our RAM-only experiment selected index 1, producing drive value 4, while keeping the startup setting intact.

| Trial | Clock | DQS/DQ profile | Positive RX windows | Median gap |
|---|---:|---|---:|---:|
| F-62 | 400 MHz | C3 | 4/20 | −3 |
| F-66 | 533 MHz | C3 | 20/20 | 20 |
| F-104 | 533 MHz | C5 | 20/20 | 18 |

All three reported success. Only the raw measurements exposed the difference. These are bank 0 delay units from one run per configuration. They don't measure SSD throughput. [Calibration results](evidence/calibration.csv)

Another surprise came from the log. F-66 printed C5, yet the profile and active RAM still held 3/3. F-104 explicitly requested C5 and read back 5/5. We kept C3 for the boot record.

## 4. Two bytes meant rewriting 448 pages

An earlier experiment had corrected a count from zero to 1662 and got past a startup loop. The drive still disappeared on normal boot. We kept that correction. The last clean control before this repair still had no PCIe endpoint.

The normal startup code copied byte 2015 of the profile into a variable it compared with `C1`. A different value took a branch around the failing path. That connected the temporary experiment to something we could test on a cold boot.

First we wrote a controller reader that compared every page with an off-drive backup. We prefilled the destination buffer with the inverse of the expected bytes to catch stale reads. The host timed out. After a warm restart we recovered the completed report. All 448 pages matched.

We then changed **one byte in each of two stored profile copies** on bank 1, copy 3. The final change preserved the previous count, bank map and spare data. The RAM diagnostic instruction never went into the permanent image.

| Page | Byte within page | Before | After |
|---:|---:|---|---|
| 0 | 2015 | C1 | 00 |
| 67 | 7551 | C1 | 00 |

The second profile begins 5,536 bytes into its page. These offsets describe this particular image. Applying them to a different NAND layout could erase a working boot block.

F-130 submitted the rewrite once. The host status read timed out again. After reset we recovered the controller's [page ledger](evidence/writer.txt). One erase, three blank checks, 448 programs and 448 verified reads. A [separate boot-record reader](../logs/independent-read.txt) matched all 8,192 bytes under ECC mode 5. The mode 3 negative control failed as it had before. SPI stayed unchanged.

## 5. What survived

With the test PC powered down and disconnected, the owner removed the ROM bridge. On [boot one](../logs/boot-1.json), the original slot negotiated PCIe x4. The model, firmware and serial matched the repaired record. Linux exposed **512,110,190,592 bytes**.

We checked that the namespace was unused, opened it exclusively, wrote distinct 1 MiB patterns at 1, 128, 256, 384 and 475 GiB, flushed, and read them back with direct I/O. We saved expected hashes off-drive before writing. The owner switched off the PSU and confirmed the bridge was off. On [boot two](../logs/boot-2.json), we rechecked identity and used read-only access. [All five hashes matched again](evidence/retention.csv).

The evidence supports a successful targeted boot-record repair. We didn't trace which copy startup consumed. At that point we hadn't completed a new low-level format, tested every sector or established long-term endurance. Linux warned about bogus namespace identifiers on both boots. Keep independent backups.

[Replay the published checks](../README.md#verify-the-evidence-offline) · [Technical notes](../docs/experiments.md)

## 6. What happened during migration

Two regions later failed to read. After rewriting them, we tried leaving 32.11 GB unallocated. The shorter checks passed, and a later full-capacity pass succeeded too. [See the exact partition boundaries, error history and limits of the evidence](../docs/capacity.md).
