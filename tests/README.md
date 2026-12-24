# Host tests

The logic of the bootloader on the PC, with doctest (SW-21). A CMake project of its own, because the root project only knows the cross compiler:

```
git submodule update --init
cmake -S tests -B build/host -G Ninja
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

| File | Tests |
|---|---|
| `image_tests.cpp` | the image check, the version of an image, the hand-off record |
| `node_tests.cpp` | the whole download: a flashing client against the node, with each failure |
| `display_tests.cpp` | what the LED stick shows in each state |
| `fakes/fakes.hpp` | the flash, the CRC unit and the CAN controller. The fake flash counts each break of the rules of the real one |
| `fakes/images.hpp` | makes valid images |

The tests are built with the address and undefined-behaviour sanitizers. The Cyphal stack and the image tool are tested in Nexus-Common. The hand-off record is checked against its reference records, which the application checks too (SW-22). The drivers are not covered here: they are checked on the bench.
