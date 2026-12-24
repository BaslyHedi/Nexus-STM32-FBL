# Software requirements

This repository implements two software elements of Nexus-Platform: the bootloader (Nexus-Physical-01-04) and the
FBL-Updater (Nexus-Physical-01-05).
The requirements on them are in Nexus-Platform and are not restated or listed here. This file holds the
software requirements derived from them (SYS-04), one block each, named `FBL-SWR-nnn`.

- **Format:** [Software requirements, in their repository](https://github.com/BaslyHedi/Nexus-Platform/blob/main/requirements/README.md#software-requirements-in-their-repository).
- **Writing rules:** [rules.md](https://github.com/BaslyHedi/Nexus-Platform/blob/main/requirements/rules.md), sections 1 and 6.
- **Links:** each is written once, in the block: `Derived-from` for the parents, `Allocated-to` for the code.
- **Check, and what is still to derive**, from a clone of Nexus-Platform:

  ```bash
  python3 tools/check-requirements.py --downstream Nexus-STM32-FBL=<path to this clone>
  ```

The owner writes them as the design is made.

## Software requirements

None yet.

## Decisions implemented

SW-01 (OpenCyphal), SW-02 (in-house Cyphal stack), SW-03 (C++17 freestanding subset), SW-07 (FBL runs from the SRAM), SW-08 (version record, offset 0x400 by SW-11), SW-09 (flash map), SW-10 (SRAM, no FPU, hand-off through the backup SRAM), SW-11 (vector table), HW-22 (the NUCLEO-H533RE).
