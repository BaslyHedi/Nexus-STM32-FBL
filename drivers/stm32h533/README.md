# STM32H533 drivers

Register-level drivers written against CMSIS device headers only: clock, GPIO, FDCAN, flash, CRC, SysTick. Shared by the bootloader and the FBL-Updater. Today: the LD2 driver, the SysTick time base and the LED stick.

- `stick/stick.{hpp,cpp}`: the WS2812B stick on PC12, SPI3 MOSI as a transmit-only master. One SPI frame of 20 bits at 16 MHz per bit of the stick.
- `stick/ws2812.hpp`: the bit timing as SPI3 makes it: the SPI3 kernel clock, the prescaler, the 20-bit codes, the MBR and DSIZE fields, all checked against the WS2812B's windows. A clock, prescaler or code change that breaks the timing fails the build.
