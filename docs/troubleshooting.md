# My Realtek SSD disappeared. Where do I start?

First decide whether you need the **files** or just want the **hardware** back. The owner of this drive accepted losing everything. If the files matter, do not initialize the disk, run a manufacturing tool or try the boot-block experiments. If the drive is unstable, stop testing and consult a data recovery specialist. The data on this drive was expendable.

[Identify the symptom](#identify-the-symptom) · [Capture inventory](#capture-inventory) · [SSDMP errors](ssdmp-errors.md) · [Read saved logs](offline-tools.md) · [Verify the result](verification.md)

## Identify the symptom

| What you see | First useful distinction | What to keep |
|---|---|---|
| No disk in the OS | Is there a PCIe endpoint at all? A USB adapter can appear on its own. | PCI tree, connection type, slot and link width |
| A controller but no disk | Is there a live NVMe controller and does it expose a namespace? | Model, firmware, namespace list and kernel errors |
| About 250 MB, RAW or Generic | Did the OS identify an enclosure, a service device or the real SSD? | Exact byte count and identity at each layer |
| SSDMP detects 512 GB | Does the OS independently show that many bytes? | Auto Detect screen and OS disk list from the same boot |
| Green Pass in seconds | Which steps actually ran? | Last ten lines of the matching session, with identifiers removed |
| Correct model but I/O stalls | Are there timeouts, resets, or repeated disconnects? | First error and subsequent reset messages in time order |
| Full capacity after repair | Did the data survive removal of all power? | Pre-write hashes, immediate readback and cold-boot comparison |

### The three identities we actually saw

| Connection and state | Observation | Interpretation for this case |
|---|---|---|
| Windows through JMS583 | JMicron Generic, 264,241,152 bytes, RAW | Exactly 252 MiB. The bridge was visible, but we had no normal 512 GB namespace. |
| Native M.2 with ROM bridge fitted | PCI ID `10ec:5765`, model `Controller`, firmware `10000000`, x1 | Service access only. Some Windows screens also showed `REALTEK_RL6577`. |
| Native M.2 after repair, ROM bridge removed | Same PCI ID, `Realtek_nvme`, firmware `VC400622`, x4 | Full 512,110,190,592 bytes. We then verified data across power loss. |

The chip itself was marked **RTS5766DL**. The PCI device number, recovery string, firmware product name and chip marking were different. Do not select a firmware family from just one of them.

A USB enclosure and a ROM bridge are different things. JMS583 is a USB-to-NVMe adapter. The ROM bridge in this story means a connection across board pads that selected service startup. We have no universal pad diagram. Never guess pad locations or handle the board under power. Disconnect mains and any other power source before physical changes.

## Capture inventory

### Linux, native M.2

From the repository root, collect this while the failure is visible. The commands below do not issue vendor-specific commands.

```sh
python3 tools/linux/inventory.py
lsblk -b -o NAME,TYPE,SIZE,MODEL,TRAN,MOUNTPOINTS
lspci -Dnn | grep -Ei 'non-volatile|nvme|10ec:5765'
lspci -tv
```

The Python tool filters for our PCI ID. An empty list can also mean you have a different controller or a USB connection. Look at the unfiltered PCI tree before drawing conclusions. With a USB adapter, also check `lsusb -t`.

If the controller is present but no namespace appears, look for the sequence of messages around detection. Some hosts restrict access to the kernel log.

```sh
sudo journalctl -k -b -o short-monotonic --no-pager | grep -Ei 'nvme|pcie|aer'
```

Use the matching upstream port from your own tree. The following example uses **our** upstream port. It was still visible even when the SSD endpoint was missing.

```sh
port=/sys/bus/pci/devices/0000:03:00.0
cat "$port/current_link_width" "$port/current_link_speed"
```

On our failed normal boots, width was zero, the endpoint was absent and the kernel had no matching NVMe controller. That established where enumeration stopped. It didn't identify the failed component. With power disconnected, a known-good spare in the same slot can help isolate a host issue. Do not move your only system disk for that test.

### Windows

```powershell
.\tools\windows\inventory.ps1
Get-Disk | Format-Table Number,FriendlyName,BusType,Size,OperationalStatus,IsBoot,IsSystem
```

Cancel any prompt to initialize a disk while diagnosing. A blank controller list behind USB is inconclusive. The bridge can expose only a USB device to Windows. Keep disk numbers local to the current session. If the drive disappears and returns, identify it again.

## Make the next observation count

1. Save a private baseline before changing anything. Include connection type, power state, model, exact capacity and firmware. Keep the serial private.
2. Keep the tool's main log and controller dump from the same attempt together. Save the original configuration before changing it. Files copied to three folders still describe one run.
3. Change one thing that can distinguish two explanations. For example, a clean PCIe link with no namespace points you in a different direction from a missing endpoint.
4. If a command times out, check the process and kernel reset state. Never assume a write failed just because the reply was lost.
5. For a public question, use the [case template](../.github/ISSUE_TEMPLATE/drive-report.md). Share the smallest useful excerpt. A dump may contain device identifiers, firmware or user data.

[Next: match the error to the stage](ssdmp-errors.md)
