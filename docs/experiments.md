# Experiment notebook

[Troubleshooting](troubleshooting.md) · [Per-bank evidence](measurements.md) · [Verification checklist](verification.md)

## Where to start reading

The key distinction is between a host command returning, the controller completing a task and NAND retaining data. Each needed its own observation. A timeout left the result unknown. We waited for the pending command and kernel reset to finish, then retrieved the retained ledger across a warm restart. We never retried an erase just because the host lost contact.

| Trial | Observation | Decision |
|---|---|---|
| B-03 | 1,000 settings, same E1 detail | Trace the first failing operation |
| T-20 | Clean pre-F9 status, failure at F9 | Test the profile's ZQ branch |
| F-32 / F-58 | [400 MHz](../logs/F-32-rx.txt) and [533 MHz](../logs/F-58-rx.txt) both reached a feature 10 failure | Inspect drive selection |
| F-62 / F-66 | [400 MHz](../logs/F-62-rx.txt) and [533 MHz](../logs/F-66-rx.txt) completed under temporary code | Compare actual timing gaps |
| F-101 / F-104 | Zero scheduler mask led to a timeout with no recorded start. [Ready run](../logs/F-104-rx.txt) completed | Require readiness and direct readback |
| F-106–108 | Reconstructed the baseline and verified the profile overlay in a model | Keep the prior 1662 count correction |
| F-109–118 | Custom controller reader compared 448 pages against the backup | Baseline matched |
| F-119–134 | Targeted NAND rebuild and retained terminal ledger | Check with an independent reader |
| F-135–143 | Record matched, mapping, timing and 1,299 context words restored | Test normal startup |
| F-146–152 | Native PCIe x4 namespace and retained data after power removal | End the repair trial |

## Interpreting the evidence

- The combined CSV includes 100 earlier cases, one K-11 observation and 1,000 B-03 cases. Rows count observations, not necessarily unique settings across runs. Decimal 225 is hexadecimal E1.
- The 1,024-byte report in [report-607.hex](../logs/report-607.hex) has six little-endian 32-bit header words followed by 1,000 detail bytes. The settings order is reconstructed from the CSV. The report independently records the details, not the original setting values.
- The RX excerpts preserve selected lines from controller logs. Gap is the reported Thin_Delay window in controller units. A positive gap indicates a usable interval in that observation. The printed final setting can disagree with active RAM.
- The trial index extracts markers from the last experiment series. A blank terminal field means the extractor did not see a terminal line. Unclassified entries are not failures.
- The verification script checks the published records for consistency. The original patterns and device dumps are not distributed. The script cannot independently reproduce a physical boot.

## Temporary code versus persistent settings

The diagnostic RAM image changed one four-byte instruction at file offset `0x2BCAC` from `e8 60 42 90` to `01 00 02 24`. This isolated the receive-drive index on one exact build. No such instruction was written to the final boot block.

In the archived normal startup code the profile byte at `0x7DF` fed a comparison against `0xC1`. The alternate branch avoided the ZQ sequence. The final candidate differed from its immediate baseline only at this field on pages 0 and 67. Earlier work had already repaired the zero count. We have no test of changing the ZQ flag alone on an untouched factory image.

| Artifact | SHA-256 |
|---|---|
| Original diagnostic input | `ffba4cb47d16f3fdacd2db3f454c6a2c04e052015b57cbbcb4269385199efc86` |
| Temporary drive611 image | `64cad545f15abbf154e143c518d3c01e1294970d1bf77c2a4a4d3b58733f7733` |
| Baseline including spare | `6398402568a775d67d45a662f8c5e3d281a243c4faa31e6bb0bb20b55a448537` |
| Candidate including spare | `0107585e86447a5e9a7656aa963de9588feb318641d3d3805b55a0052d5ef4cb` |
| Packed candidate | `2b5824bf6bbd9f5e560e72b4a54437c0eaef443704130ce00b52741aab93f7eb` |
| F-119 writer | `5c7e2e5c87218761511dd8f76d116b9638cdc4a9fde8930ac863adf04f8bf7f8` |

The packed image changed two data bytes and eight page-checksum bytes. The writer checked payload FNV `5e773621` and table FNV `67894d2a`. The separate boot reader matched the first 8,192 bytes at bank 1, copy 3. Bank 3, copy 186 was an unchanged control.

## What to collect before comparing another drive

Record the physical slot, link width, controller and NAND revision, firmware, capacity in bytes, active profile and exact stage where progress stops. Keep original backups off the test PC and make sure you can restore them. Redact serials, hostnames, raw device memory and personal data before opening an issue. A drive with the same retail label may have a different controller or flash geometry.
