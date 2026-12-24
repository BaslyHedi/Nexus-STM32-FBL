# Cyphal scope of the FBL

What the in-house stack has to do for the download, and nothing more (SW-02). IDs and versions are checked against the Cyphal Specification v1.0, revision 2025-05-16 (OpenCyphal, CC BY 4.0). On the author's machine the copy is in the untracked `vendor/datasheets/4.1-Software/` of Nexus-Platform.

| Port | Type version | Role in the FBL | Direction | Multi-frame |
|---|---|---|---|---|
| `uavcan.node.Heartbeat`, subject 7509 | 1.0 | Announce the node, mode software update | publish | no |
| `uavcan.node.GetInfo`, service 430 | 1.0 | Report versions and name (T1.1, T1.2) | serve | response |
| `uavcan.node.ExecuteCommand`, service 435 | 1.3 | Receive `COMMAND_BEGIN_SOFTWARE_UPDATE` (65533), the parameter is the file path | serve | request |
| `uavcan.register.Access`, service 384 | 1.0 | Report the version strings of the bootloader and the application (SW-13), read only | serve | request and response |
| `uavcan.register.List`, service 385 | 1.0 | Name the two registers | serve | response |
| `uavcan.file.GetInfo`, service 405 | 0.2 | Learn the size of the image before the erase, and the progress shown on the LEDs | client | request and response |
| `uavcan.file.Read`, service 408 | 1.1 | Pull the image block by block | client | response |

The numbers of the ports, the nodes, the registers and the status codes come from the CAN matrix (SW-14), through the header that the build generates from it (SW-20).

**The bus clock.** 500 kbit/s from the 24 MHz crystal, polled reception (SW-19).

**Update procedure** (spec section 5.3.9 and the ExecuteCommand type). The roles swap: the host is the client of ExecuteCommand and the server of `file.Read`. The node answers SUCCESS or an error status, and repeats `file.Read` until the file is complete. A second request while one is running aborts and restarts it, unless it names the same file. The heartbeat mode is software update as long as the FBL runs. The node that sends the request has to be the file server.

| Request | Answer |
|---|---|
| `COMMAND_BEGIN_SOFTWARE_UPDATE` with a path | SUCCESS |
| The same with an empty path | BAD_PARAMETER |
| The same after a good download, just before the reset | BAD_STATE |
| Any other command | BAD_COMMAND |

**The size first** (`uavcan.file.GetInfo` 0.2: `Error.1.0 error`, `truncated uint40 size`, then the timestamp and the flags). Before the erase, the node asks the host for the size of the file it was given. The path is up to 256 bytes, so the request is multi-frame; the response is 13 bytes, multi-frame too on classic CAN.

| Answer | What the node does |
|---|---|
| Size from 1 byte to the length of the application region (256 KB, SW-09) | Erase, then pull the image; the size is the progress total shown on the LEDs ([led-patterns.md](led-patterns.md)) |
| Size above the application region | Fail with `image_too_large` before anything is erased: bank 2 keeps the image it has |
| Size 0, an error, not a readable file | Fail with `file_error`, before the erase too |
| No answer | Fail with `transfer_timeout`, before the erase too (SW-18) |
| During the pull, more data than the size, or a short read before it | Fail with `size_mismatch`: the file changed on the host |

The size from GetInfo only bounds and shows the download. The image is checked on its own terms (SW-17), not against it.

**No answer.** Each request has 1 s and is sent 3 times (SW-18).

**The status code of the heartbeat** (SW-16). A failure stays until the next request.

| Code | Name | When |
|---|---|---|
| 0 | `idle` | waiting, or asking the size of the file |
| 1 | `erasing` | erasing the application region |
| 2 | `receiving` | pulling and programming the blocks |
| 3 | `checking` | checking the image in the flash |
| 16 | `crc_error` | the image in the flash is not valid (SW-17): its CRC, its length, its record or its vector table |
| 17 | `image_too_large` | the file does not fit the application region |
| 18 | `transfer_timeout` | the file server does not answer |
| 19 | `flash_error` | the flash reported an error on an erase or a write |
| 20 | `file_error` | the file server reported an error, or the file is empty |
| 21 | `size_mismatch` | the file is not as long as announced |

**Heartbeat limits** (spec, `uavcan.node.Heartbeat`): publish at least every 1 s (`MAX_PUBLICATION_PERIOD`). Other nodes treat the node as offline after 3 s without one (`OFFLINE_TIMEOUT`). The erase runs one 8 KB sector at a time between two passes of the main loop, so the heartbeat goes on.

**Limits that keep it small.** One node. One reassembly session at a time in each direction: one for the requests that arrive, one for the responses, so a tool that asks for the node info does not break a download. No dynamic allocation. Classic CAN only.

**Layers, in build order.** Transfer CRC. CAN identifier. Transmit with segmentation. Receive with reassembly and the transfer-ID rules. Serialization of the seven types. The node. Where each stands: [`../cyphal/README.md`](../cyphal/README.md).

**Checked against.** The specification's examples on the host, and `yakut` on the bench ([`../tools/README.md`](../tools/README.md)).
