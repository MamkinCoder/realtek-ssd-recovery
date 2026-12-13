# Historical repair sources

**Offline reference only.** These snapshots preserve the actual design, including destructive routines. They are outside the default build. The original host checks, exact device images and private workspace are not present. Relative paths refer to the original experiment directories. Never fill gaps with a dump from another drive.

| Source | Role |
|---|---|
| native_nvme_probe.c | Early Linux controller experiments including active commands |
| boot-read.c | Host for the independent record reader |
| reader.py, reader-test.py | F-109 controller comparison loop and Unicorn fixture |
| pack-input.py | Sparse encoding and per-page round trip |
| build.py | Original descriptor and checksum qualification image |
| arm.py, writer-test.py | Historical count-trial writer generator and simulated failure cases |
| run.c, pi_recovery_sequence.h | Historical staging and command transport |

The successful writer reused the count-trial executable with two revised checksums loaded twice. The original generator here contains the previous constants. The final image is identified in the [experiment notes](../docs/experiments.md). Replaying the historical count trial would undo the later repair.

Prerequisites included our own ROM and SPI baselines, the vendor's exact runtime, a full copy-specific backup including spare data, an independently verified layout and a known rollback path. None can be inferred from a controller ID. The controller code assumes little-endian MIPS and fixed addresses. The simulation fixtures use Python and Unicorn.
