# Nexus-STM32-FBL

The bare-metal flash bootloader of the STM32H533: receives an application image over Cyphal/CAN, verifies it and jumps to it (SW-01).

Part of NEXUS. The definition, decisions and phase plan live in
[Nexus-Platform](https://github.com/BaslyHedi/Nexus-Platform); this repository cites decision IDs (`HW-nn`, `SW-nn`) from there and never restates them.

**Status:** the FBL takes an application over CAN, checks it and starts it; checked on the bench with the USB adapter. Next: an application that hands a request over, and the FBL-Updater. Build: [`cmake/README.md`](cmake/README.md). Host tests: [`tests/README.md`](tests/README.md). Flash, debug and download: [`tools/README.md`](tools/README.md). Phase 1 of the plan is in `system/phases.md` in Nexus-Platform.

## What it implements

- Software elements: the bootloader (Nexus-Physical-01-04) and the FBL-Updater (Nexus-Physical-01-05). The software requirements derived from theirs are in [`docs/requirements.md`](docs/requirements.md).
- Decisions: SW-01 (OpenCyphal), SW-02 (in-house Cyphal stack), SW-03 (C++17 freestanding subset), SW-07 (FBL runs from the SRAM), SW-08 (version record, offset 0x400 by SW-11), SW-09 (flash map), SW-10 (SRAM, no FPU, hand-off through the backup SRAM), SW-11 (vector table), SW-12 (memory map in one C header), SW-13 (version registers), SW-14 (CAN matrix), SW-16 (status codes), SW-17 (length and CRC, valid image), SW-18 (entry, hand-off record, time-outs), SW-19 (clocks, polled bus), SW-20 (Nexus-Common as a submodule), SW-21 (host tests), SW-22 (the shared code in Nexus-Common), HW-22 (the NUCLEO-H533RE).

## Layout

| Folder | Owns |
|---|---|
| `src/` | the bootloader: `boot`, `image`, `update`, `node`, `leds`, `port` |
| `drivers/` | `startup` (vector table, reset sequence), `runtime` (the memory functions GCC calls), `stm32h533` (register-level drivers) |
| `updater/` | the FBL-Updater image |
| `linker/` | linker scripts, and the template of the memory map |
| `tests/` | host tests of the bootloader logic, and the fakes of its hardware |
| `tools/` | OpenOCD configurations, and how to flash, debug and download |
| `version/` | the version record placed in the image |
| `third_party/` | pinned CMSIS, test framework, Nexus-Common at a tag: the CAN matrix, the Cyphal stack, and the contract with the application (memory map, image record, hand-off record, image tool) |
| `cmake/` | toolchain file, compile options, project settings, post-build steps |
| `docs/` | software requirements, design, Cyphal scope, LED patterns |

## Licence

Apache-2.0 ([`LICENSE`](LICENSE)). Free to use, reuse and adapt as long as you keep the [`NOTICE`](NOTICE) and credit the source.
