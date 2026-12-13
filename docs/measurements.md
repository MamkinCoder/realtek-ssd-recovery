# What the measurements actually showed

## An ID is a small test

The controller marking was RTS5766DL. An independent flash ID read returned `45 3E 98 03 76 64 08 1E`, reported as SanDisk 112-layer BiCS5 TLC, SBI5. In one controlled service session the utility listed banks 00, 01, 04, 05, 08, 09, 12 and 13 with that ID. A later reconnect showed only Bank00. The internal firmware trials below use logical indices 0 through 7. Do not infer a physical die map from those two numbering schemes.

The ID result established that the chips answered that request. It didn't test the high-speed receive path, ECC on a stored page or the translation from a logical disk address to a flash page.

## One changed measurement changed the conclusion

The normal-boot trace showed an earlier feature 02 check passing for value 07, followed by a later ZQ error. The earlier success could not establish the value immediately before F9. We ran a separate controller experiment with three observations per logical bank. Both trials used the same diagnostic firmware. We changed the standalone poll selector to match the one associated with F9.

| Trial | Before F9 | F9 | After F9 |
|---|---|---|---|
| [T-12, original poll](../logs/T-12-banks.csv) | 8 clean | 8 with 1/E1 | 8 clean |
| [T-20, matched poll](../logs/T-20-banks.csv) | 8 clean | 8 with 1/E1 | 8 with 1/E1 |

Each cell summarizes eight observations. The wait result was zero throughout. The status and detail were separate fields. In T-20, a successful wait still accompanied an error. The post-F9 error remained visible when measured using the matched selector. The earlier clean poll did not prove that the error cleared.

The CSV columns `start` and `end` are report cursor positions. Their difference is not a time measurement. These traces don't distinguish a physical reference fault from a protocol, setup or reporting problem.

## The second failure was easier to isolate

After the ZQ branch was skipped, the trace repeatedly showed this pair.

```text
000086f4 [Nand Tx] OCD = 10, (FcMode = 2, Clock mode = 15, 400MHz)
00008712 SetFeature Fail,bank 0,FAddr=0x00000010
```

The first 10 is decimal drive data. The second is a hexadecimal feature address. Treating them as the same number obscured the problem. The receive path used the setting as an index, computing twice the index plus two. Index 4 produced 10. Our temporary diagnostic selected index 1 and got 4. F-62 and F-66 then finished without the bank 0 feature error. [Original trace](../logs/F-32-rx.txt)

## Why the clock comparison matters

Changing clock profiles changed **nine named settings across nineteen bytes**. These included channel and global delay, the polling setting, clock mode and five PHY timing words. See the [named differences](../configs/timing-differences.csv) and [input byte differences](../configs/timing-bytes.csv).

That makes the result a profile comparison. It cannot tell us whether the higher clock alone improved the result. Mode 15 had only four positive receive windows out of twenty. Mode 16 had twenty. Both runs reported the same terminal status. These were individual runs on one drive and the measurements were for bank 0.

The termination experiment was separate. At 533 MHz we held the rest of the input fixed and changed DQS and DQ termination from C3 to C5. Post-run memory confirmed 3/3 for F-66 and 5/5 for F-104. Both had positive windows in all samples, but C3 had the larger median gap. We kept C3.

## Why an apparently successful format was insufficient

Earlier work produced a readable system block. Its count field was zero. Changing the count to 1662 let a traced startup proceed beyond a loop, yet the endpoint was still missing after an unbridged boot. A later clean control ruled out the tracing image as the sole explanation for that failure.

The final change preserved that earlier correction. Its two page offsets came from one profile offset and two different starting positions. Page 0 starts the record at byte 0. Page 67 starts it at byte 5,536. Adding 2,015 gives byte 7,551. The diagram describes one backup layout only.

```text
448 stored pages
  each page       16,384 data bytes + 64 spare bytes
  captured size    7,368,704 bytes
  page 0           profile begins at 0       changed byte 2,015
  page 67          profile begins at 5,536   changed byte 7,551
  all other pages  preserved
```

In the independent reader, bank 1 copy 3 returned all 8,192 expected bytes in ECC mode 5. The same row returned raw status 0442 in mode 3, just as the earlier negative control had. A failed read using a different ECC setting cannot by itself prove a bad page. [Independent reader report](../logs/independent-read.txt)

[Experiment IDs and image hashes](experiments.md) · [Verification checklist](verification.md)
