# STM32H533 drivers

Register-level drivers written against CMSIS device headers only: clock, GPIO, FDCAN, flash, CRC, SysTick. Shared by the bootloader and the FBL-Updater. 
- `clock/`: starts the 24 MHz crystal, for the CAN only (SW-19).
- `fdcan/`: FDCAN2 on PB12 and PB13, classic CAN at the bit timing of the CAN matrix, polled, one filter.
- `flash/`: erases a sector and writes 16 bytes in the application region, without waiting. A double ECC error on a read raises the NMI, which it handles.
- `crc/`: the CRC unit as the CRC-32 of zlib.
- `backup/`: takes the hand-off record from the backup SRAM and erases it.
- `system/`: the unique ID, the reset, the jump to an application.
- `leds/`, `tick/`: LD2 and the SysTick time base.

- `stick/stick.{hpp,cpp}`: the WS2812B stick on PC12, SPI3 MOSI as a transmit-only master. One SPI frame of 20 bits at 16 MHz per bit of the stick.
- `stick/ws2812.hpp`: the bit timing as SPI3 makes it: the SPI3 kernel clock, the prescaler, the 20-bit codes, the MBR and DSIZE fields, all checked against the WS2812B's windows. A clock, prescaler or code change that breaks the timing fails the build.
