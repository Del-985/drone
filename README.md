# Drone Build

Experimental embedded operating systems research. No flight-ready software, operational hardware integration, or aviation certification is provided.

## Operating Systems

- **FlightOS (`drone-os/`):** Experimental onboard operating system targeting the **NXP S32G-VNP-RDB3** (S32G3 family, ARM64 AArch64, little-endian). Current active version: `0.2.0-dev`.
- **LandOS (`ground-os/`):** Independent ground monitoring operating system. **Suspended** until communications hardware is selected. Current version: `0.1.0` (do not modify without explicit authorization).

## Current Status (`0.2.0-dev`)

- **Host-tested & CI-verified (`0.1.0` complete):** Build infrastructure, GCC/Clang host smoke tests, AArch64 freestanding compile checks, same-toolchain reproducibility check, and QEMU availability check. All 14 GitHub Actions runs on `main` through commit `f07c617` passed.
- **Implemented (offline / header-only):** Shared C++20 utilities under `shared/include/` (`0.2.0`), offline diagnostic record contracts, telemetry schema, and 100 value-initialized offline administrative/diagnostic/maintenance counters (not live flight telemetry).
- **Not implemented:** Executable kernel, startup initialization, runtime memory management, scheduling, interrupt handling, device drivers, live telemetry, live communications, QEMU guest boot, or physical S32G3 hardware execution.

## Build & Verification Commands

```sh
make test                          # Host C++20 smoke tests (GCC by default)
make test HOST_CXX=clang++         # Host C++20 smoke tests (Clang)
make arm-check                     # Freestanding AArch64 compile checks (drone-os & ground-os)
sh tools/check-reproducibility.sh  # Same-toolchain clean-build object comparison
sh tools/check-emulator.sh         # Verifies qemu-system-aarch64 and generic virt machine availability
```

Verification levels are kept distinct:
- **Host tests** validate portable logic on the development/CI host only.
- **AArch64 compile checks** compile freestanding `.o` objects (`probe.o` and `foundation_headers.o`) without linking a bootable kernel.
- **QEMU checks** confirm emulator availability only; no guest boot test exists yet.
- **Hardware testing** has not been performed.

## Documentation

- [Roadmap](docs/roadmap.md)
- [Architecture](docs/architecture.md)
- [Shared Foundation](docs/foundation.md)
- [Changelog](CHANGELOG.md)
