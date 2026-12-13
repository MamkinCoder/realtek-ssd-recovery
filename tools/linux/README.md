# Linux tools

Start with `python3 tools/linux/inventory.py`. It searches sysfs for all matching PCI IDs and reports namespace sizes in bytes. An empty list means no matching PCI function was found. The older `check.py` is a fixture for our specific PCI topology, including the upstream port. Its "capacity candidate only" result is intentionally provisional.

## Research probes

On Linux, `make probes` compiles the following C programs into `build/`. Compilation does not open a device.

| Source | Output |
|---|---|
| ledger.c | Retained controller progress markers and, in full mode, page ledger and SPI data |
| boot-record.c | Staged reader results, DMA buffers and SPI snapshot |
| die-map-probe.c | Bank mapping registers |
| timing-probe.c | Timing and ECC registers |
| full-context.c | Controller context for comparison with a known baseline |

These historical readers use vendor-specific commands and the address map of our bench firmware. They select a single matching PCI ID. They cannot establish disk ownership, controller revision or layout. The project used separate host checks before every operation. Do not run these probes on a healthy SSD or use them as generic discovery tools. A read can stall the controller. Raw output may contain private data or firmware.
