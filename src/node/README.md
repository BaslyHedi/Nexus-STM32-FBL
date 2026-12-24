# Node

The Cyphal node of the FBL: where the Cyphal stack of Nexus-Common meets the bootloader. The scope is in [`../../docs/cyphal-scope.md`](../../docs/cyphal-scope.md).

- `node.hpp`: the services it answers, the heartbeat, the frames in and out.
- `file_client.hpp`: asks the file server for the size and the blocks that the update wants, with the time-outs and the repeats (SW-18).
