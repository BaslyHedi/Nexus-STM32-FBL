# Nexus-STM32-FBL

The bare-metal flash bootloader of the STM32H533 (NUCLEO-H533RE, HW-22): receives an application image over Cyphal/CAN, verifies it and jumps to it (SW-01).

Consumes a Nexus-Common tag (`third_party/nexus_common`): the CAN matrix, the Cyphal stack and the contract with the application (SW-22). A change to one of these is made there, not here. Small by design: no RTOS.

## Conventions

- Decisions are made in Nexus-Platform (`decisions/`). Cite their IDs here; do not restate them.
- **No em-dashes anywhere.** Use a spaced hyphen, a colon or a comma.
- Every source file opens with the header of [`docs/file-headers.md`](docs/file-headers.md). C++ comments are `/* */` only, never `//`.
- Branch before the first edit; one branch per session; merge through a PR on the owner's go.
- The project's goal is learning, not speed. No dates in plans.

## Requirements

- The requirements on the software elements are in Nexus-Platform (`requirements/components/`). Cite their IDs; do not restate or list them.
- The software requirements derived from them are in [`docs/requirements.md`](docs/requirements.md), as `FBL-SWR-nnn` blocks (SYS-04). The format is owned by `requirements/README.md` in Nexus-Platform, the writing rules by `requirements/rules.md`.
- Each link is written once, in the block: `Derived-from` for the parents, `Allocated-to` for the code. No coverage table. Numbers are never reused.
- A software requirement changes in the same PR as its code. The owner writes them: propose one, do not add one unasked.
- After changing them, run the checker from a clone of Nexus-Platform and fix each `FAIL`: `python3 tools/check-requirements.py --downstream Nexus-STM32-FBL=<path to this clone>`.
