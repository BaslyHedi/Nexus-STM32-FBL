# Tools

The OpenOCD configurations for the ST-LINK, and how to stamp, download, flash and debug. The image tool is `stamp_image.py` of Nexus-Common (SW-22).

## Stamp an application

The FBL starts an image only when its version record holds its length and its CRC (SW-17). The build of an application leaves them erased, and this tool writes them:

```
python3 third_party/nexus_common/stm32/tools/stamp_image.py app.bin -o app_stamped.bin
python3 third_party/nexus_common/stm32/tools/stamp_image.py --check app_stamped.bin
```

It refuses an image without a version record, linked for another address, or too large. An application flashed by the ST-LINK has to be stamped too.

## Download over CAN

With the USB adapter (CANable 2.0) and [yakut](https://github.com/OpenCyphal/yakut). The bus is 500 kbit/s. How the adapter appears depends on its firmware:

| Firmware | Appears as | To get `can0` |
|---|---|---|
| slcan, on the adapter now | `/dev/serial/by-id/usb-Openlight_Labs_CANable2*` | `sudo slcand -o -c -s6 <device> can0`, then `sudo ip link set can0 up` |
| candleLight (`gs_usb`) | `can0` | `sudo ip link set can0 up type can bitrate 500000 sample-point 0.875` |

yakut does not ship the standard message definitions. Once, at the commit that the CAN matrix names:

```
git clone https://github.com/OpenCyphal/public_regulated_data_types.git
git -C public_regulated_data_types checkout 86e2f332
mkdir -p ~/.cyphal
cp -r public_regulated_data_types/uavcan public_regulated_data_types/reg ~/.cyphal/
```

Without them yakut stops with `No module named 'uavcan'`. The first command after that takes a moment: yakut compiles them into `~/.pycyphal`.

```
export CYPHAL_PATH=$HOME/.cyphal
export UAVCAN__CAN__IFACE=socketcan:can0
export UAVCAN__CAN__MTU=8
yakut monitor                                  # listens only, needs no node ID

export UAVCAN__NODE__ID=126                    # the Tester (SW-15)
cp app_stamped.bin images/nexus.rt-1.0-1.2.app.bin
yakut file-server --update-software 10 images
```

- **The name of the file** tells yakut what it is: node name, hardware version, software version 1.2. yakut updates only to a version above the one in the node info, which is 0.0 without a valid application.
- **Give the node ID, 10.** Without it yakut skips a node that is already in the software update mode, which the FBL always is.
- **The file server has to be the node that sends the request** (SW-18), so one command does both. It asks once: start it again for another try.
- **An application that is running** has to hand the request over itself. The FBL is not on the bus then.

Run on the bench with yakut 0.14.2: the monitor, the node info, the registers, and the file server up to the refusal of a file that is too large. A whole download was run with a test client, not yet with yakut.

## Flash and debug

Through the STLINK-V3EC on the NUCLEO-H533RE, with **ST's OpenOCD fork** and `gdb-multiarch`. The stock OpenOCD 0.12.0 has no STM32H5 target. In VS Code, with the extensions of `.vscode/extensions.json` (Cortex-Debug for the debugger).

| File | Use |
|---|---|
| `openocd/fbl.cfg` | STLINK-V3EC, SWD (`stlink-dap`), the H5 target, NRST. Connects to a running core without resetting it. |
| `openocd/connect-under-reset.cfg` | added after `fbl.cfg` to flash and to launch a debug session: holds NRST while connecting |

**Tasks** (`Terminal > Run Task`): `FBL: build` (the default build task, both variants), `FBL: flash release (SREC)`, `FBL: flash debug (ELF)`, `FBL: read version record`. A flash builds first, erases only the sectors the image covers (SW-04), verifies and resets.

**Debug** (`Run and Debug`): `flash and debug` builds, flashes the variant's `.elf` and stops in `main`; `attach` stops the running core with no load and no reset, and the image on the chip has to be the variant chosen. The debug variant (`-Og`) steps line by line; the release one (`-Os`) is the image that ships.

On the command line (the binary is the one installed below):

```
~/.local/openocd-st/bin/openocd -f tools/openocd/fbl.cfg -f tools/openocd/connect-under-reset.cfg \
        -c "program build/output/FBL_Nexus.srec verify reset exit"
```

### Installing ST's OpenOCD

```
git clone https://github.com/STMicroelectronics/OpenOCD.git ~/work/tools/OpenOCD-ST
sudo apt install autoconf automake libtool libusb-1.0-0-dev libhidapi-dev libjaylink-dev
cd ~/work/tools/OpenOCD-ST
./bootstrap && ./configure --prefix=$HOME/.local/openocd-st --enable-stlink --disable-werror
make -j"$(nproc)" && make install
```

`--disable-werror` is needed with GCC 14 and newer: the fork's older drivers trigger `-Wcalloc-transposed-args`. Built from `c8d973b` on 2026-11-01 (`0.12.0+dev-gc8d973b`). `launch.json` and `tasks.json` call `~/.local/openocd-st/bin/openocd`.

### Things to know

- **The H5 target script prints an error at start-up** (`stm32h5x_mmw ... mem2array` in the `examine-end` event, and `DEPRECATED! use 'read_memory'` after a reset). The examination succeeds and flashing, verifying and debugging work.
- **`flash info` shows 32 KB blocks.** Those are the write-protection groups (4 sectors). The sectors are 8 KB and a program erases only the sectors the image covers.

- **Connect under reset to flash.** The image found on a new board slept or took the SWD pins, and the plain connection failed. Holding NRST works whatever the image does. OpenOCD keeps NRST low after that connection until a reset command, so Attach must not use that file: it would find the core in reset.
- **A breakpoint in the SRAM code is set after the start-up copy.** The FBL runs from the SRAM (SW-07). The Cortex-M4 of the F407 only reached addresses below `0x20000000`, so a breakpoint in `.ram_image` was a `BKPT` instruction that GDB wrote into the SRAM, and the start-up copy would overwrite one written before it. The Cortex-M33's breakpoint unit does reach the SRAM (a hardware breakpoint at `main` hit before the copy, checked on the Nucleo), so this workaround may be dropped; it still works. `launch.json` therefore runs the start-up code to `__main_veneer` (a hardware breakpoint, in the flash, after the copy) before the breakpoints of the editor are set, at the launch and at every restart or reset. Breakpoints in `Reset_Handler`, `Reset_Main` and anything else in `.boot_text` are hardware ones and work from the first instruction.
- **`__main_veneer` is made by the linker** for the call from the flash to `main` in the SRAM, too far for a `bl` (`drivers/startup/startup.cpp`). If it ever disappears, the launch fails at the `eval` line: run to another address in `Reset_Main` after the copy.
- **No register view yet.** Cortex-Debug shows the peripherals from an SVD file, which is not in `vendor/` (`svdFile` in `launch.json`).
