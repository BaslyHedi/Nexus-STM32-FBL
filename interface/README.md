# Interface

The contract between the bootloader and what it loads, and between this repository and its consumers. Plain C headers (`.h`), so the Zephyr application can include them unchanged.

| File | Holds |
|---|---|
| `include/nexus_fbl/memory_map.h` | the flash and SRAM regions, the version slot, the hand-off region (SW-09, SW-10) |
| `include/nexus_fbl/image_record.h` | the offsets in the version record (SW-08, SW-17) |
| `include/nexus_fbl/hand_off.h` | the hand-off record (SW-18) |
| `linker/memory_map.ld.in` | the template of `memory_map.ld`, with the checks of the layout |

**The memory map is written once, in the C header** (SW-12). The C++ code includes it. The build runs the C preprocessor over `memory_map.ld.in` and puts `memory_map.ld` in the build tree, where `fbl.ld` finds it. The application includes the same header.

Two rules follow from the linker reading the same macros as the compiler: the values are plain hexadecimal, with **no C suffix** (`0x00040000`, not `0x00040000u`, which `ld` rejects) and **no `ld` suffix** (not `256K`, which C rejects). The linker script keeps its `ASSERT`s: they check the layout itself (no overlap, the application inside bank 2, the version record in place), no longer a copy against another.

The flash addresses are fixed by SW-09: FBL `0x08000000` to `0x0801FFFF`, CFG and NvM after it in bank 1, the application from `0x08040000` (bank 2).
