# LEDs

The three LED patterns of the bootloader (T1.3): FBL idle, FBL receiving, FBL-Updater running. The fourth state, the application, has its pattern in `Nexus-STM32-App`. The patterns themselves are written in [`../../docs/led-patterns.md`](../../docs/led-patterns.md).

- `patterns.hpp`: each pattern as a `constexpr` table of steps, one row per row of the doc, with `static_assert`s on the step count and the duration. A step holds a frame: one 4-bit level per LED of the stick, LED 1 in bits 0 to 3. LD2 shows LED 1. A state has a pattern for LD2 and one for the stick, sharing a table where they show the same thing. The chase rotation is `constexpr` and checked there too.
- `player.hpp`, `player.cpp`: turns a millisecond clock into the frame due. It does not drive the LEDs, the caller writes the frame, so it has no hardware dependency and a host test can drive it with any sequence of times. One player per output, started on the same tick.
- `compose.hpp`: the progress fill (bytes received and size into 0 to 32, then into a frame) and two frames combined, the higher level winning per LED.
- `render.hpp`: the colours, and a frame in a colour turned into the 24 bytes of the stick, green, red, blue, LED 1 first.
- `display.hpp`: puts a look and the progress on the two outputs, which it takes as template parameters. An output is written only when it changes.
- `looks.hpp`: what each FBL state shows, its LD2 pattern, its stick pattern, the stick's colour and its background (the colour of the LEDs at level 0, dark except on the FBL-Updater), and whether the progress fill runs under it (receiving only).

The bytes go to the stick through the driver in [`../../drivers/stm32h533/stick/`](../../drivers/stm32h533/stick/).

`compose.hpp` and `render.hpp` are `constexpr` and checked with `static_assert`s; `main.cpp` includes them, so the checks run on every build.

A pattern needs a pass duration above zero: the player walks through steps in a loop, and a pattern of 0 ms steps would never leave it. The `static_assert` on the duration rules that out.
