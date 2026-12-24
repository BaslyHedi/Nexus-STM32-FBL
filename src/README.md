# Bootloader

The bootloader (Nexus-Physical-01-04): everything specific to the FBL, written against the concepts in `port/` and the Cyphal stack of Nexus-Common.

| Folder | Holds |
|---|---|
| `boot/` | `main`, the entry rule, the hand-off record |
| `image/` | what a valid image is, and its version |
| `update/` | the update state machine |
| `node/` | the Cyphal node: services, file client, heartbeat |
| `leds/` | the LED patterns |
| `port/` | what the logic needs from the hardware |

Only `boot/main.cpp` names the drivers. The other folders take the hardware as template parameters, so the host tests run the same code against fakes. The flow is in [`../docs/design.md`](../docs/design.md).
