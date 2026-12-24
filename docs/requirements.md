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

The owner decides them; they change in the same pull request as their code. The FBL-Updater has none yet.

## Software requirements

**Start**

### FBL-SWR-001

**Statement.** When the device leaves the reset with a handed-over software-update request, the bootloader shall start the download of the file named in the request.

- Derived-from: Nexus-Physical-01-04-R013
- Allocated-to: src/boot/entry.hpp, src/boot/hand_off.hpp, src/boot/main.cpp
- Design: docs/design.md
- Verification: Test src/boot/entry.hpp, tests/node_tests.cpp
- Decisions: SW-18

### FBL-SWR-002

**Statement.** When the device leaves the reset without a handed-over software-update request, the bootloader shall jump to the application if the application region holds a valid image.

- Derived-from: Nexus-Physical-01-04-R005
- Allocated-to: src/boot/entry.hpp, src/boot/main.cpp, drivers/stm32h533/system/system.cpp
- Design: docs/design.md
- Verification: Test src/boot/entry.hpp, T1.1
- Decisions: SW-18

### FBL-SWR-003

**Statement.** If the application region holds no valid image at the reset, then the bootloader shall wait for a software-update request on the bus.

- Derived-from: Nexus-Physical-01-04-R007
- Allocated-to: src/boot/entry.hpp, src/boot/main.cpp
- Verification: Test src/boot/entry.hpp, T1.1
- Decisions: SW-18

### FBL-SWR-004

**Statement.** When the bootloader has read the hand-off record, the bootloader shall clear the magic value of the hand-off record.

- Derived-from: Nexus-Physical-01-04-R013
- Allocated-to: drivers/stm32h533/backup/backup.cpp
- Verification: Test T1.1
- Decisions: SW-10, SW-18

### FBL-SWR-005

**Statement.** If the CRC of the hand-off record differs from the computed CRC, then the bootloader shall ignore the hand-off record.

- Derived-from: Nexus-Physical-01-04-R013
- Allocated-to: src/boot/hand_off.hpp
- Verification: Test tests/image_tests.cpp
- Decisions: SW-18

### FBL-SWR-006

**Statement.** The bootloader shall execute from SRAM1.

- Derived-from: Nexus-Physical-01-04-R008
- Allocated-to: linker/fbl.ld, drivers/startup/startup.cpp
- Verification: Inspection of the link map of each build
- Decisions: SW-07, SW-10

**Valid image**

### FBL-SWR-007

**Statement.** The image check shall reject an image whose CRC-32 differs from the CRC in the version record.

- Derived-from: Nexus-Physical-01-04-R004, Nexus-Physical-01-04-R005
- Allocated-to: src/image/image.hpp, drivers/stm32h533/crc/crc.cpp
- Verification: Test tests/image_tests.cpp
- Decisions: SW-17

### FBL-SWR-008

**Statement.** The image check shall reject an image whose length in the version record exceeds the 256 KiB of the application region.

- Derived-from: Nexus-Physical-01-04-R004
- Allocated-to: src/image/image.hpp
- Verification: Test tests/image_tests.cpp
- Decisions: SW-09, SW-17

### FBL-SWR-009

**Statement.** The image check shall reject an image whose initial stack pointer lies outside the SRAM.

- Derived-from: Nexus-Physical-01-04-R005
- Allocated-to: src/image/image.hpp
- Verification: Test tests/image_tests.cpp
- Decisions: SW-17

### FBL-SWR-010

**Statement.** The image check shall reject an image whose reset handler lies outside the image.

- Derived-from: Nexus-Physical-01-04-R005
- Allocated-to: src/image/image.hpp
- Verification: Test tests/image_tests.cpp
- Decisions: SW-17

### FBL-SWR-011

**Statement.** If the flash reports a double ECC error during the image check, then the image check shall reject the image.

- Derived-from: Nexus-Physical-01-04-R006, Nexus-Physical-01-04-R007
- Allocated-to: src/image/image.hpp, drivers/stm32h533/flash/flash.cpp
- Verification: Test tests/image_tests.cpp
- Decisions: SW-17

**Download**

### FBL-SWR-012

**Statement.** When a software-update request arrives, the bootloader shall request the size of the file from the requesting node before the erase of the application region.

- Derived-from: Nexus-Physical-01-04-R002, Nexus-Physical-01-04-R021
- Allocated-to: src/update/update.hpp, src/node/file_client.hpp
- Design: docs/cyphal-scope.md
- Verification: Test tests/node_tests.cpp
- Decisions: SW-18

### FBL-SWR-013

**Statement.** If the size of the file exceeds the 256 KiB of the application region, then the bootloader shall end the update with the status code image_too_large before the erase of the application region.

- Derived-from: Nexus-Physical-01-04-R019, Nexus-Physical-01-04-R021
- Allocated-to: src/update/update.hpp
- Design: docs/cyphal-scope.md
- Verification: Test tests/node_tests.cpp
- Decisions: SW-09, SW-16

### FBL-SWR-014

**Statement.** If the file server leaves a request without an answer for 1 s, then the bootloader shall repeat the request up to 2 times.

- Derived-from: Nexus-Physical-01-04-R002, Nexus-Physical-01-04-R006
- Allocated-to: src/node/file_client.hpp
- Verification: Test tests/node_tests.cpp
- Decisions: SW-18

### FBL-SWR-015

**Statement.** If the file server leaves the third request without an answer for 1 s, then the bootloader shall end the update with the status code transfer_timeout.

- Derived-from: Nexus-Physical-01-04-R006, Nexus-Physical-01-04-R019
- Allocated-to: src/node/file_client.hpp, src/update/update.hpp
- Design: docs/cyphal-scope.md
- Verification: Test tests/node_tests.cpp
- Decisions: SW-16, SW-18

### FBL-SWR-016

**Statement.** If the file server reports an error, then the bootloader shall end the update with the status code file_error.

- Derived-from: Nexus-Physical-01-04-R019
- Allocated-to: src/update/update.hpp
- Design: docs/cyphal-scope.md
- Verification: Test tests/node_tests.cpp
- Decisions: SW-16

### FBL-SWR-017

**Statement.** If the number of received bytes differs from the size of the file, then the bootloader shall end the update with the status code size_mismatch.

- Derived-from: Nexus-Physical-01-04-R019
- Allocated-to: src/update/update.hpp
- Design: docs/cyphal-scope.md
- Verification: Test tests/node_tests.cpp
- Decisions: SW-16

### FBL-SWR-018

**Statement.** If the flash reports an error on an erase or a write, then the bootloader shall end the update with the status code flash_error.

- Derived-from: Nexus-Physical-01-04-R019
- Allocated-to: src/update/update.hpp, drivers/stm32h533/flash/flash.cpp
- Design: docs/cyphal-scope.md
- Verification: Test tests/node_tests.cpp
- Decisions: SW-16

### FBL-SWR-019

**Statement.** If the image check rejects the downloaded image, then the bootloader shall end the update with the status code crc_error.

- Derived-from: Nexus-Physical-01-04-R004, Nexus-Physical-01-04-R019
- Allocated-to: src/update/update.hpp
- Design: docs/cyphal-scope.md
- Verification: Test tests/node_tests.cpp
- Decisions: SW-16, SW-17

### FBL-SWR-020

**Statement.** When a software-update request for a different file arrives during an update, the bootloader shall restart the update with the new file.

- Derived-from: Nexus-Physical-01-04-R002
- Allocated-to: src/node/node.hpp, src/update/update.hpp
- Design: docs/cyphal-scope.md
- Verification: Test tests/node_tests.cpp

### FBL-SWR-021

**Statement.** When a software-update request for the file of the running update arrives, the bootloader shall continue the update.

- Derived-from: Nexus-Physical-01-04-R002
- Allocated-to: src/node/node.hpp
- Design: docs/cyphal-scope.md
- Verification: Test tests/node_tests.cpp

### FBL-SWR-022

**Statement.** When the image check accepts the downloaded image, the bootloader shall reset the device.

- Derived-from: Nexus-Physical-01-04-R005
- Allocated-to: src/boot/main.cpp, drivers/stm32h533/system/system.cpp
- Verification: Test T1.1
- Decisions: SW-18

### FBL-SWR-023

**Statement.** When a valid software-update request arrives after a failed update, the bootloader shall clear the failure status code before the answer to the request.

- Derived-from: Nexus-Physical-01-04-R019
- Allocated-to: src/node/node.hpp, src/update/update.hpp
- Verification: Test tests/node_tests.cpp
- Decisions: SW-16

**Bus**

### FBL-SWR-024

**Statement.** The bootloader shall clock FDCAN2 from the 24 MHz crystal of the MCU board.

- Derived-from: Nexus-Physical-01-04-R001
- Allocated-to: drivers/stm32h533/clock/clock.cpp, drivers/stm32h533/fdcan/fdcan.cpp
- Verification: Test T1.1
- Decisions: SW-14, SW-19

### FBL-SWR-025

**Statement.** The bootloader build shall fail if the version of the CAN matrix differs from the version pinned in the project settings.

- Derived-from: Nexus-Physical-01-04-R001
- Allocated-to: cmake/nexus-common.cmake, cmake/project-settings.cmake
- Verification: Test cmake/nexus-common.cmake
- Decisions: SW-20

### FBL-SWR-026

**Statement.** If the bus takes no frame for 1 s, then the bootloader shall discard the frames that wait for transmission.

- Derived-from: Nexus-Physical-01-04-R006
- Allocated-to: src/node/node.hpp
- Verification: Test tests/node_tests.cpp

### FBL-SWR-027

**Statement.** If FDCAN2 enters the bus-off state, then the bootloader shall restart FDCAN2.

- Derived-from: Nexus-Physical-01-04-R006, Nexus-Physical-01-04-R007
- Allocated-to: drivers/stm32h533/fdcan/fdcan.cpp
- Verification: Test T1.1

### FBL-SWR-028

**Statement.** While an update runs, the bootloader shall publish the heartbeat at the rate set in the CAN matrix.

- Derived-from: Nexus-Physical-01-04-R014
- Allocated-to: src/node/node.hpp
- Verification: Test tests/node_tests.cpp
- Decisions: SW-14

### FBL-SWR-029

**Statement.** When asked for a register outside the version registers of the CAN matrix, the bootloader shall answer with the empty value.

- Derived-from: Nexus-Physical-01-04-R012
- Allocated-to: src/node/node.hpp
- Design: docs/cyphal-scope.md
- Verification: Test tests/node_tests.cpp
- Decisions: SW-13

### FBL-SWR-030

**Statement.** When asked for the list of registers, the bootloader shall report the name of each version register of the CAN matrix.

- Derived-from: Nexus-Physical-01-04-R012
- Allocated-to: src/node/node.hpp
- Design: docs/cyphal-scope.md
- Verification: Test tests/node_tests.cpp
- Decisions: SW-13

### FBL-SWR-031

**Statement.** When an update has started the erase of the application region, the bootloader shall report a zero-length string in the application version register.

- Derived-from: Nexus-Physical-01-04-R016
- Allocated-to: src/node/node.hpp
- Verification: Test tests/node_tests.cpp
- Decisions: SW-13

**LEDs**

### FBL-SWR-035

**Statement.** If an update fails, then the bootloader shall show the idle pattern without the progress fill.

- Derived-from: Nexus-Physical-01-04-R010
- Allocated-to: src/leds/looks.hpp, src/leds/display.hpp
- Design: docs/led-patterns.md
- Verification: Test tests/display_tests.cpp, T1.3

### FBL-SWR-032

**Statement.** While the size of the image is unknown, the receiving pattern shall show the comet without the progress fill.

- Derived-from: Nexus-Physical-01-04-R011
- Allocated-to: src/leds/display.hpp, src/leds/compose.hpp
- Design: docs/led-patterns.md
- Verification: Test src/leds/compose.hpp, T1.3

### FBL-SWR-033

**Statement.** While the bootloader receives an image, the receiving pattern shall fill the LED stick in 32 steps in proportion to the received bytes.

- Derived-from: Nexus-Physical-01-04-R011
- Allocated-to: src/leds/compose.hpp, src/leds/display.hpp
- Design: docs/led-patterns.md
- Verification: Test src/leds/compose.hpp, T1.3

### FBL-SWR-034

**Statement.** When the bootloader ends, the bootloader shall switch off each LED of the LED stick.

- Derived-from: Nexus-Physical-01-04-R011
- Allocated-to: src/leds/display.hpp, src/boot/main.cpp
- Design: docs/led-patterns.md
- Verification: Test T1.3

## Decisions implemented

SW-01 (OpenCyphal), SW-02 (in-house Cyphal stack), SW-03 (C++17 freestanding subset), SW-07 (FBL runs from the SRAM), SW-08 (version record, offset 0x400 by SW-11), SW-09 (flash map), SW-10 (SRAM, no FPU, hand-off through the backup SRAM), SW-11 (vector table), SW-12 (memory map in one C header), SW-13 (version registers), SW-14 (CAN matrix), SW-16 (status codes), SW-17 (length and CRC, valid image), SW-18 (entry, hand-off record, time-outs), SW-19 (clocks, polled bus), SW-20 (Nexus-Common as a submodule), SW-21 (host tests), SW-22 (the shared code in Nexus-Common), HW-22 (the NUCLEO-H533RE).
