# Boot

- `main.cpp`: the wiring. Takes the hand-off record, checks the application, then jumps or runs the main loop. The only file that names the drivers.
- `entry.hpp`: the entry rule (SW-18), one `constexpr` function checked by `static_assert`s. The forced stay, planned, is one more input there.
- `hand_off.hpp`: reads the hand-off record of `interface/include/nexus_fbl/hand_off.h`.
