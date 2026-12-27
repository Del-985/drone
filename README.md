# Drone Build

Experimental embedded operating systems research. No flight-ready software, operational hardware integration, or aviation certification is provided.

## Operating Systems

- **FlightOS (`drone-os/`):** Experimental onboard operating system, version `0.8.0` (experimental software milestone). Its memory architecture, execution architecture, and executable image are for isolated QEMU `virt` testing; NXP S32G-VNP-RDB3 memory integration and hardware execution are not implemented or verified.
- **LandOS (`ground-os/`):** Independent ground monitoring operating system. Development resumed for read-only offline protocol compatibility. Current released version: `0.1.0`; no live communications implemented.

## Current Status (`0.8.0`)

- **Host-tested & CI-verified (`0.2.0` complete):** Shared foundation, GCC/Clang host smoke tests, freestanding AArch64 compile checks, and reproducibility check were verified at commit `2602ff9` / CI run #15.
- **Experimental kernel (`0.3.0-dev`):** AArch64 startup, a minimal kernel entry, and PL011 output are built for direct QEMU `virt` ELF boot, verified at commit `97e7361` / CI run #16.
- **Memory architecture (`0.4.0` complete on QEMU `virt`):** A static non-overlapping region map, bounded bump allocator, and fixed-block pool are tested on the host and by the QEMU `virt` kernel self-test (verified at commit `3efe2f1` / CI run #18). The QEMU linker arena and PL011 map are emulator-specific; MMU/page tables are not yet implemented.
- **Execution architecture (`0.5.0-dev` complete on QEMU `virt`):** EL1 exception vectors (`ESR/ELR/FAR` hex diagnostics), GICv2 + generic timer tick, and a deterministic bounded cooperative scheduler are verified at commit `466cf2b` / CI `Build checks` #34.
- **System interfaces (`0.6.0-dev` complete on QEMU `virt`):** Bounded SPSC IPC message channel and fixed-capacity service registry interface are verified at commit `9ced7f6` / CI `Build checks` #47.
- **Offline telemetry architecture (`0.7.0-dev` complete on QEMU `virt`):** The original 100-field offline dictionary (since replaced by revision 3, 52 typed fields) wired into bounded little-endian recorder over the `0.6.0` IPC channel is verified at commit `a086c0b` / CI `Build checks` #59. Verified QEMU `virt` boot markers: `FlightOS 0.7.0-dev`, `TARGET: qemu-virt-aarch64`, `EXC: OK`, `MEM: OK`, `TIMER: OK`, `SCHED: OK`, `IPC: OK`, `SVC: OK`, `TLM: OK`, `BOOT: OK`.
- **Communications experiment (0.8.0):** In-memory framing and sequence checks for offline records. The selected Telit FN990A40 has a read-only, transport-independent AT commissioning probe with simulated responses. See [protocol notes](docs/offline-frames.md) and [FN990A40 driver](docs/fn990a40-driver.md). PCIe is primary, with USB as intended fallback. [PCIe root-port, endpoint provisioning, interrupt and DMA ownership software](docs/pcie-host.md) and [USB enumeration/EHCI control schedules](docs/usb-host.md) are implemented and mock-tested. Physical host initialization, real DMA isolation and interrupt routing, modem MHI integration, USB fallback and packet data are pending. See [PCIe audit handoff](docs/pcie-audit.md).
- **Implemented (offline / header-only):** Shared C++20 utilities under `shared/include/` (`0.2.0`), offline diagnostic record contracts, telemetry schema, and a 52-field typed offline dictionary across nine categories. See [offline schema](docs/offline-schema.md) for scope and types.
- **Live kernel diagnostics (QEMU only):** A typed single-context state store accepts measured kernel boot duration, build/schema identity, completed self-test outcome, and managed heap capacity/availability. The foreground loop emits recurring timestamped heap samples on the emulator serial console. No real aircraft or network integration.
- **Not implemented:** MMU/page tables, general-purpose runtime memory management, production device drivers, live aircraft sensor telemetry, live network communications, or S32G-VNP-RDB3 memory integration and hardware execution.

## Build & Verification Commands

```sh
make test                          # Host C++20 smoke tests (GCC by default)
make test HOST_CXX=clang++         # Host C++20 smoke tests (Clang)
make arm-check                     # Freestanding checks, including the normal QEMU virt ELF
make drone-os-kernel DIAGNOSTICS=1  # Separate diagnostic ELF with portable mock suites
sh tools/check-reproducibility.sh  # Same-toolchain clean-build object comparison
sh tools/test-qemu-boot.sh         # Diagnostic ELF boot smoke test on QEMU virt
DIAGNOSTICS=0 sh tools/test-qemu-boot.sh # Normal ELF boot smoke test
sh tools/check-emulator.sh         # Verifies qemu-system-aarch64 and generic virt machine availability
```

Verification levels are kept distinct:
- **Host tests** validate portable logic on the development/CI host only.
- **AArch64 checks** compile freestanding probe/header objects and link `flightos-qemu-virt.elf`.
- **QEMU boot check** runs both profiles in CI with QEMU `virt`. The normal ELF retains intrinsic kernel boot checks but excludes portable communications and device mock suites. The separate diagnostic ELF additionally checks UART markers (`FlightOS 0.8.0`, `TARGET: qemu-virt-aarch64`, `EXC: OK`, `MEM: OK`, `TIMER: OK`, `IRQ REG: OK`, `SCHED: OK`, `IPC: OK`, `SVC: OK`, `TLM: OK`, `COMMS: OK`, `PCIE ENDPOINT MOCK: OK`, `PCIE ROOT MOCK: OK`, `PCIE MOCK: OK`, `USB MOCK: OK`, `MODEM MOCK: OK`, `LIVE: OK`, `BOOT: OK`). This is not a custom bootloader or an S32G3 hardware test.
- **Memory map scope:** The region table and arena addresses describe the QEMU `virt` machine only; they are not an NXP S32G-VNP-RDB3 map. MMU/page tables and S32G3 memory integration are not implemented.
- **NXP S32G-VNP-RDB3 testing** has not been performed; hardware boot support is not implemented or claimed.

## Documentation

- [Roadmap](docs/roadmap.md)
- [Architecture](docs/architecture.md)
- [Shared Foundation](docs/foundation.md)
- [Changelog](CHANGELOG.md)
