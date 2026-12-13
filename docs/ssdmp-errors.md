# SSDMP errors and misleading successes

These are observations from **one RTS5766DL / SanDisk BiCS5 drive**. The numbers below are useful search terms. We did not establish a universal Realtek error dictionary.

## Look at the name of the stage first

| Message or symptom | What happened here | Next thing to distinguish |
|---|---|---|
| `Tag info path invalid` | An early MPTool attempt stopped after detection. | Check the package's file paths and missing inputs before blaming NAND. We have no confirmed fix for this message. |
| `banka1_llf.ram` missing | An early package lacked an expected input. | Check archive completeness and the selected station. Do not borrow the file from another NAND family. |
| `NandType : SBI5, bank*.ram file -> NandType : 5VSS, Config mismatch` | Auto Detect found our flash but the SSV5 package was wrong. | Match the full ID, firmware family and support list. Changing the displayed model won't change the payload. |
| `Generate Config` failure | Seen at steps 01 and 04 in different paths. | Save the actual generated profile and first failing line. Some attempts gave no detailed code. |
| `Write setting to OTP -> Fail` | Also appeared in logs where the next device setting check passed. | Preserve the log. Do not enable fuse programming to clear this message. |
| `Llf Init` with `0x1440` | Seen at steps 13 and 17. | Check whether the session ever reached Do LLF. This code did not isolate a NAND command. |
| `Llf Init` with `0x0001` | The same generated configuration could give a different generic error. | Check station, boot state and transport before attributing the difference to a setting. |
| `Do LLF` with `0x0004` | Init had already passed. | Save the later stage's own result. A shared response buffer made freshness uncertain. See the [mailbox test](#why-we-stopped-trusting-0004). |
| `Flash fail(SET_FEATURE), 0xff02` | One RDT run reached this on all eight banks. | Find the last successful operation in the controller log. FF02 did not uniquely identify which operation failed. |
| `Set odt drive diff fail` | Appeared after a speed transition in the run 34 dump. | Compare feature 10, feature 02 and subsequent calibration evidence separately. |
| `Ignoring bogus Namespace Identifiers` | Linux warned on both successful cold boots. | Verify slot, serial, firmware, capacity and persistence independently. We did not resolve this warning. |

## Three examples from the bench

**Run 19, green in zero seconds.** The log contained Check CP Pattern and Clear DL Tag and setting in SPI. Then it said Pass. Unplugging and reconnecting still produced a 252 MiB RAW device. We found no completed low-level format in that run. Clearing a tag is itself a change to the device.

**Runs 34 and 35, different failure stages.** Run 34 passed Init and reached Do LLF. Its firmware output reported a speed switch followed by the ODT error. Run 35 stopped earlier at Init with 1440. The order of reset and detection differed. Merging their logs would falsely connect the later feature error with the earlier host code.

**F-101 and F-104, same explicit C5 settings.** With a zero scheduler mask, even delaying the first status read by 30 seconds ended in a timeout. The retained log had zero calibration starts. The later ready run produced a fresh start and a terminal success. A zero mask is a reason to stop on this setup. A nonzero value alone cannot guarantee success.

## Why we stopped trusting 0004

In a December 1 comparison, changing only `LLF_INIT_WAIT_TIME` from 1 to 10 seconds allowed Init to pass. Do LLF then reported 0004. Increasing `LLF_ALL_WAIT_TIME` from 5 to 20 seconds did not change it. Changing NAND ODT from 0 to 2 also gave the same result. All three attempts produced the same 80 KiB dump hash. Those are historical observations, not recommended defaults.

Two saved 512-byte replies from separate runs were also identical. Both began with `00 64 04 00`. The host interpreted the last two bytes of that header as the little-endian value 4. We later found that the flash-ID utility and SSDMP used the same response buffer. Both replies had the measured NAND ID in all eight expected positions and zeros beyond the ID table.

We had evidence of what the host read. We lacked proof that the formatter had freshly produced it. The [offline mailbox check](offline-tools.md#check-a-saved-512-byte-reply) identifies that pattern. A changed buffer could also come from an unrelated command, so compare the order of operations and any matching controller trace.

## USB transport can obscure the failure

On Windows we saw UASPStor event 129 during stalled commands through the JMS583. One ODT experiment loaded its profile but never logged a test step. We therefore excluded it as an actual test of ODT. A separate seating problem also affected enumeration. Correcting it restored the small service disk, not a working 512 GB drive. Native M.2 later exposed the Realtek device independently of the USB adapter.

Use the Windows System log to correlate reset times with an existing run. This example only reads events.

```powershell
Get-WinEvent -FilterHashtable @{ LogName = 'System'; Id = 129 } -MaxEvents 20 |
    Select-Object TimeCreated, ProviderName, Id, Message
```

Check the provider and device for each event. This query includes other disks. A storage reset alone cannot distinguish the adapter, driver, command or NAND as the cause.

## What the archive supports

- [21 paired Windows Init failures](../logs/windows-init.csv) had matching configuration captures. The tool labeled four as step 13 and the remaining seventeen as step 17. All reported 1440. This is a selected failure set, not a failure rate.
- A separate host-log count found 18 Do LLF errors of 0004 and one FF02 after Init passed. Those counts are not additional results for the same 21 rows.
- Four native comparisons reached Init success and Do LLF 0004 with drive 4, drive 2, NAND ODT disabled or differential mode disabled. Those changes did not produce a successful format.
- Changing the nominal capacity to 256 GB and back to 512 GB did not resolve Init. Clear All, Force Inherit DBT and Check Bad Before Erase were also unsuccessful. These options can be destructive.
- A missing configuration item appeared in four OTP-related debug records. Do LLF also failed in runs without that step. We did not program OTP.

## Keep the evidence layers separate

A PCIe link, an accepted host command, an Init pass, a completed AutoK, a completed Do LLF and persistent user data answer six different questions. Our final repair was a targeted boot-record change. It did not establish a successful stock Do LLF sequence.

[Package and configuration guide](../configs/README.md) · [Inspect saved logs](offline-tools.md) · [Controller measurements](measurements.md)
