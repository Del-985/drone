# Architecture

Independent experimental Drone RTOS and dedicated Ground OS kernels; shared portable utilities only. Neither kernel may import the other. AArch64 little-endian is the initial target. C++20, C17 and assembly are permitted. Production code has no third-party application dependencies; established cryptography and required firmware are explicit exceptions. Development tools are permitted. Native graphics are planned for Ground OS.

## Engineering rules
Use strict compiler warnings, explicit error handling, bounded resources, portable interfaces and independent tests. Keep experimental code isolated from flight-critical hardware. Independent safety review is required before any aviation use.

## Verification
Host smoke tests use GCC and Clang. Cross-compilation checks use GCC for AArch64. Reproducibility checks compare clean builds of both object scaffolds using the same toolchain and checkout. QEMU checks verify emulator availability and the generic virt machine; no guest boot is claimed.

## Release criteria
Infrastructure release requires successful CI, documented boundaries, independent compile targets and reproducibility checks. Boot images, hardware validation, operational safety and full cross-environment reproducibility remain future work.
