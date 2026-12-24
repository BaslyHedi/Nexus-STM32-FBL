# Update

- `update.hpp`: the update state machine: size, erase, receive and program, check. It says what it needs from the file server and does not know the bus. The states are in [`../../docs/design.md`](../../docs/design.md).
- `status.hpp`: the status codes, with the values of the CAN matrix (SW-16).
