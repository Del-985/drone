# Drone Build

Experimental embedded operating systems research. No flight-ready software, operational hardware integration, or aviation certification is provided.

## Operating Systems

- **FlightOS (`drone-os/`):** Experimental onboard operating system, active version `0.3.0-dev`. Its initial executable image is for isolated QEMU `virt` testing; NXP S32G-VNP-RDB3 boot support is not implemented or verified.
- **LandOS (`ground-os/`):** Independent ground monitoring operating system. **Suspended** until communications hardware is selected. Current version: `0.1.0` (do not modify without explicit authorization).

## Current Status (`0.3.0-dev`)

- **Host-tested & CI-verified (`0.2.0` complete):** Shared foundation, GCC/Clang host smoke tests, freestanding AArch64 compile checks, and reproducibility check were verified at commit `2602ff9` / CI run #15.
- **Experimental kernel (`0.3.0-dev`):** AArch64 startup, a minimal kernel entry, and PL011 output are built for direct QEMU `virt` ELF boot. QEMU execution is an isolated emulator check only; it does not imply S32G3 boot compatibility.
- **Implemented (offline / header-only):** Shared C++20 utilities under `shared/include/` (`0.2.0`), offline diagnostic record contracts, telemetry schema, and 100 value-initialized offline administrative/diagnostic/maintenance counters (not live flight telemetry).
- **Not implemented:** Runtime memory management, scheduling, interrupt handling, production device drivers, live telemetry, live communications, or physical S32G3 hardware execution.

## Build & Verification Commands

```sh
make test                          # Host C++20 smoke tests (GCC by default)
make test HOST_CXX=clang++         # Host C++20 smoke tests (Clang)
make arm-check                     # Freestanding checks, including the QEMU virt ELF
sh tools/check-reproducibility.sh  # Same-toolchain clean-build object comparison
sh tools/test-qemu-boot.sh         # Direct ELF boot smoke test on QEMU virt
sh tools/check-emulator.sh         # Verifies qemu-system-aarch64 and generic virt machine availability
```

Verification levels are kept distinct:
- **Host tests** validate portable logic on the development/CI host only.
- **AArch64 checks** compile freestanding probe/header objects and link `flightos-qemu-virt.elf`.
- **QEMU boot check** runs that ELF directly with QEMU `virt` and checks UART markers. This is not a custom bootloader or an S32G3 hardware test.
- **NXP S32G-VNP-RDB3 testing** has not been performed; hardware boot support is not implemented or claimed.

## Documentation

- [Roadmap](docs/roadmap.md)
- [Architecture](docs/architecture.md)
- [Shared Foundation](docs/foundation.md)
- [Changelog](CHANGELOG.md)
