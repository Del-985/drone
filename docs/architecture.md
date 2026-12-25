# Architecture

## Operating System Separation

The repository contains two independent experimental operating systems sharing only architecture-independent utilities under `shared/include/`. Neither OS may import the other's kernel or internal headers.

- **FlightOS (`drone-os/`):** Experimental onboard operating system. Active development version: `0.2.0-dev`.
- **LandOS (`ground-os/`):** Independent ground monitoring operating system. Suspended at `0.1.0` until communications hardware is selected.

Directory names (`drone-os/`, `ground-os/`) and Make targets (`drone-os`, `ground-os`) are preserved.

## Target Hardware & Toolchain

- **Selected FlightOS board:** NXP S32G-VNP-RDB3 (S32G3 processor family).
- **Architecture:** ARM64 AArch64, little-endian.
- **Languages:** C++20 primary; C17 and assembly where appropriate.
- **Compilation:** Freestanding (`-ffreestanding -fno-exceptions -fno-rtti`), strict warnings (`-Wall -Wextra -Wpedantic -Werror`).
- **Build & verification tools:** GNU Make, GCC, Clang, QEMU, GitHub Actions.
- **Dependencies:** Minimal third-party production dependencies; established cryptography and required manufacturer firmware are explicit exceptions.
- **Boot strategy:** Custom bootloader development is explicitly canceled. Manufacturer-provided boot infrastructure is retained; compatibility with the experimental kernel is unverified.

## Engineering Priorities

- Redundancy, robustness, durability, reliability, maintainability, and deterministic behavior where applicable.
- Comprehensive automated testing, explicit error handling, bounded resources, and portable interfaces.
- **Availability target:** `99.999%` is an aspirational engineering target to evaluate, **not** an achieved reliability figure.
- **Telemetry distinction:** The existing 100-field dictionary under `drone-os/include/offline_telemetry_dictionary.hpp` holds value-initialized offline administrative, diagnostic, and maintenance counters (`Validity::unavailable`). It does **not** represent live flight telemetry.

## Verification Tiers

1. **Host testing (`make test`):** Compiles and runs C++20 tests on the host using GCC and Clang (currently decoupled from suspended `ground-os/` tests).
2. **AArch64 compile checks (`make arm-check`):** Cross-compiles freestanding objects (`probe.o` and `foundation_headers.o` for `drone-os`; `probe.o` for `ground-os`). Does not link an executable kernel.
3. **Reproducibility checks (`tools/check-reproducibility.sh`):** Byte-for-byte comparison of clean-build `.o` outputs using the same toolchain and checkout.
4. **Emulator checks (`tools/check-emulator.sh`):** Verifies `qemu-system-aarch64` availability and the generic `virt` machine only; no guest boot test exists yet.
5. **Hardware testing:** Not yet performed.
