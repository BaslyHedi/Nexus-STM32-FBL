# Third party

Pinned external code, as git submodules. Nothing is copied in by hand. After a clone: `git submodule update --init`.

| Submodule | Pinned at | Why |
|---|---|---|
| `cmsis_core` | `v5.9.0` | Cortex-M33 core headers (`core_cm33.h`, intrinsics) |
| `cmsis_device_h5` | `v1.7.0` | STM32H533 registers (`stm32h533xx.h`) and `system_stm32h5xx.h` |
| `nexus_can_utils` | `v0.1.0` | the CAN matrix and its generator |
| `doctest` | `v2.5.3` | the host tests |

**The two CMSIS modules move together.** ST requires a consistent CMSIS Core and Device set. This pair is the one listed in the STM32CubeH5 V1.7.0 release notes (3 June 2026): CMSIS v5.9.0 with STM32H5xx CMSIS V1.7.0. Change both or neither.

CMSIS is used header-only, as SYSTEM include paths, with `-DSTM32H533xx` (`third_party/CMakeLists.txt`). `system_stm32h5xx.c` and ST's startup file are not compiled.

**`nexus_can_utils`** (SW-20): `cmake/can-matrix.cmake` runs its generator at configure time and fails when the version of the matrix is not `NEXUS_CAN_MATRIX_VERSION` (`cmake/project-settings.cmake`). A new tag changes both, in one commit. The generator needs Python with PyYAML (`python3-yaml`). The repository is private: a clone needs access to it.

**`doctest`** is used by the host tests only (SW-21).
