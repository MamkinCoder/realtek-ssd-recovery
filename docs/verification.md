# How we decided the repair was real

A completed command, a bootable controller and durable storage are different milestones. This page describes our evidence standard. It is not a command sequence for writing someone else's disk.

## Before a destructive trial

- Make the data-loss decision explicit. Assume the entire target can be lost. Do not use any of these experiments to rescue the only copy of a file.
- Establish the target's physical path, controller identity and the roles of **all** other disks. Keep the operating system and evidence on separate storage. Disconnect unrelated removable media where practical.
- Confirm stable power. Back up the entire affected region, including spare data where applicable. Compare the live contents against that backup and make sure the rollback path actually applies to this layout.
- Record the exact old and new hashes, expected byte differences, intended observation and a stop condition. Avoid changing multiple persistent candidates at once.
- Stop on an unexpected identity, lost endpoint, conflicting reads, a busy target or a missing rollback. Never infer that a timed-out erase should be retried.

## Read the writer's result

Our [ledger](../success-story/evidence/writer.txt) begins with a terminal header. The remaining 448 lines are indexed in hexadecimal. The last line is 1BF, decimal 447. A run that stopped early would have failed the check even if the host had reported success.

| Check | Evidence in this case |
|---|---|
| Controller reached the intended end | State 7, terminal 5445524D |
| Erase completed | Wait 0 and status 6B010000 |
| Blank controls | Three expected responses on pages 0, 1 and 447 |
| Complete coverage | Issued, completed and verified counts all 448 |
| Per-page completion | Program and read tags matched each page index and verified was 1 |
| Independent observation | A separate reader matched the 8,192-byte record after restart |
| Scope | Full SPI hash unchanged during the final repair |

Those constants belong to our instrumentation. They are not vendor-wide success codes.

## Confirm a native disk

The [first boot](../logs/boot-1.json) showed the repaired drive as nvme0n1. On the [second boot](../logs/boot-2.json) it was nvme1n1. The system disk took the other number each time. This is why a saved device name is unsafe.

For each boot, verify the upstream link, PCI ID, physical path, model, serial, firmware, namespace size and system mounts. Our exact capacity was 512,110,190,592 bytes, or 1,000,215,216 units of 512 bytes. A partition or file system was unnecessary for this test.

## Distinguish immediate readback from persistence

On our expendable, unmounted, unused target we used an exclusive block-device handle and direct I/O. Distinct random 1 MiB patterns were generated in advance. Their expected SHA-256 values were saved on another machine. The five **byte offsets** are in the [retention CSV](../success-story/evidence/retention.csv).

After flushing the writes, we compared direct reads with those hashes. Then the PC shut down, the owner switched off the PSU and the next boot occurred without the ROM bridge. We identified both disks again and opened the target read-only for a second comparison. All five matched.

**Never copy these offsets onto a disk with data.** Even apparently unused regions may contain metadata. A file-based test on a disposable volume is a different experiment and does not establish physical placement.

## What we still don't know

Five samples cover 5 MiB. They cannot establish that all addresses are unique, every NAND block is healthy, power interruption during a write is safe, or long-term retention is reliable. We never established the cause of the original fault. Linux ignored bogus namespace identifiers even after repair. Keep backups and treat recurring timeouts, resets, disappearing capacity or a single hash mismatch as reasons to stop trusting the drive.
