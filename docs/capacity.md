# Did leaving 6.3% unused help?

On December 14, 2026, we tried a **480 GB partition layout** on the recovered ADATA. All recorded checks on that layout passed. A later full-capacity pass also succeeded. We could not isolate the effect of leaving space unused.

**If you're here because a drive boots but files fail to copy, preserve the source.** Our initial [power-loss checks](verification.md) passed, yet a later migration exposed two unreadable regions. The experiments below destroyed the contents of the test SSD.

## What changed in R06

We discarded the entire test namespace, then created a GPT with two partitions. The controller continued to expose 512,110,190,592 bytes. The 480 GB figure includes the EFI partition. No filesystem had been created yet.

| Saved GPT region | First 512-byte sector | Last sector inclusive | Size |
| --- | ---: | ---: | ---: |
| EFI | 2,048 | 2,099,199 | 1 GiB |
| Linux | 2,099,200 | 937,498,623 | 935,399,424 sectors |
| Unallocated before backup GPT | 937,498,624 | 1,000,215,182 | 32,110,895,104 bytes |

That leaves about 6.27% outside the partitions for potential overprovisioning. The discard told the controller it could release old data. Leaving the tail unallocated kept ordinary partition writes out of that range. We have no measurement of how much physical spare space the firmware gained. Both previous failures were **inside** the Linux partition's address range. The layout did not exclude them or identify weak NAND blocks.

## What passed, in order

| Run | Observation |
| --- | --- |
| R01–R03 | Direct reads repeatedly failed at LBAs 834541824 and 834542080. Rewriting the two 128 KiB regions from the intact source restored readable data. SMART already showed 320 media errors and repeated failures did not increment it. |
| R04, before the layout change | Compared 9 GiB sampled across 144 GiB. Separately wrote and verified the 1 GiB window starting at 397 GiB containing both failures. Both checks passed. |
| R07–R08, 480 GB layout | 4 GiB random writes passed CRC32C verification and a delayed reread. |
| R10–R11, same layout | 84 GiB sequential write starting 340 GiB into partition 2 passed immediate and delayed verification. End temperatures reached 76–77 °C. |
| R12, same layout | 16 GiB of random I/O with 16 KiB blocks in the first 300 GiB of partition 2 passed verification. SMART remained at 320. |
| R13 onward | We saved the GPT, then overwrote it for whole-device testing. The 480 GB layout was temporary. |
| R15A, full namespace | An offset-dependent pattern passed across all 512,110,190,592 bytes including the tail. The coverage audit recorded 121 read jobs with no gaps. SMART still showed 320 media errors and no critical warning. |

The last saved update reviewed here records R15B resuming after heatsink installation. Its final result and any later restoration of the GPT are outside this snapshot.

## What we still don't know

The captured stock configuration had `RemapEn=1`. The recovery profile used `RemapEn=0` after a capacity initialization failure. Our R09 review linked this setting to formatter geometry. The recovery image also had zero for `RemapProPerBankSize`. Changing the flag alone would leave that size at zero. We couldn't establish whether the running firmware retires newly failing blocks. The saved defect-table pages matched across the firmware changes.

For this drive, **zero new SMART errors was insufficient evidence**. The counter stayed flat even during confirmed read failures. Compare actual data against an independent copy and keep backups. One complete pass cannot establish long-term reliability.
