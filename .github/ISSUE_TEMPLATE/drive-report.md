---
name: Drive report
about: Compare a failed or successful drive with the documented case
title: "[Drive report] "
---

Please remove serials, hostnames, usernames, paths and QR codes. Do not upload raw dumps or proprietary packages.

## What are you trying to preserve?

Do you need the original data, or is the device expendable?

## Hardware

- Retail model and capacity
- Controller marking and PCI ID, if already known
- NAND ID and package marking, if already known
- Native PCIe or USB, including adapter model
- OS, kernel or Windows version

## What does the OS see?

- Upstream link width and endpoint presence
- Model and firmware, without serial number
- Exact namespace size in bytes or no namespace
- Did this change after a full power cycle?

## What happened?

- Last known good state and first observed symptom
- Tool version, station and profile source, if used
- Last successful stage, first failing stage and error code
- Did the controller actually finish, or did the host time out?
- Changes already made and any readback evidence

Include a short redacted text excerpt from a single attempt. Do not run a new destructive experiment just to fill in this form.
