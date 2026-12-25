# Architecture

## Operating System Separation

The repository contains two independent experimental operating systems sharing only architecture-independent utilities under `shared/include/`. Neither OS may import the other's kernel or internal headers.

- **FlightOS (`drone-os/`):** Experimental onboard operating system. Active development version: `0.4.0-dev`. The initial kernel image and memory layout are specific to QEMU `virt` testing.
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

## Initial Kernel Foundation

- `drone-os/arch/aarch64/entry.S` provides a primary-core startup entry, parks secondary cores, initializes the stack and `.bss`, then calls the kernel entry.
- `drone-os/platform/qemu-virt/linker.ld` lays out a direct-load ELF at `0x40000000` for QEMU `virt` only.
- `drone-os/drivers/pl011_uart.hpp` provides minimal polling output for QEMU `virt` PL011 UART0 at `0x09000000` only.
- `make arm-check` builds `build/drone-os/flightos-qemu-virt.elf`; `sh tools/test-qemu-boot.sh` directly boots it with QEMU and checks the UART banner using `timeout 10s qemu-system-aarch64 -machine virt -cpu cortex-a53 -m 128M -nographic -monitor none -serial stdio -kernel build/drone-os/flightos-qemu-virt.elf`.
- This emulator image and its memory/peripheral addresses do not establish NXP S32G-VNP-RDB3 compatibility. S32G3 boot support and physical hardware execution are not implemented or verified.

## Experimental Memory Architecture (`0.4.0-dev`)

- `drone-os/memory/region_map.hpp` provides a constexpr-validatable static region map with checked half-open range arithmetic.
- `drone-os/memory/bump_allocator.hpp` provides bounded aligned allocations from a caller-owned arena; `fixed_pool.hpp` provides a bounded bitmap-backed fixed-block pool. Neither calls libc heap functions or allocates dynamically.
- The QEMU `virt` linker script reserves a 64 KiB arena between the stack and remaining image space. These addresses and the PL011 region are for QEMU `virt` only.
- The boot self-test validates the memory region table and exercises both allocators before printing `MEM: OK`.
- This is not MMU support: page tables, virtual memory, and NXP S32G-VNP-RDB3 memory-map integration are not implemented or claimed.

## Engineering Priorities

- Redundancy, robustness, durability, reliability, maintainability, and deterministic behavior where applicable.
- Comprehensive automated testing, explicit error handling, bounded resources, and portable interfaces.
- **Availability target:** `99.999%` is an aspirational engineering target to evaluate, **not** an achieved reliability figure.
- **Telemetry distinction:** The existing 100-field dictionary under `drone-os/include/offline_telemetry_dictionary.hpp` holds value-initialized offline administrative, diagnostic, and maintenance counters (`Validity::unavailable`). It does **not** represent live flight telemetry.

## Verification Tiers

1. **Host testing (`make test`):** Compiles and runs C++20 tests on the host using GCC and Clang (currently decoupled from suspended `ground-os/` tests).
2. **AArch64 compile checks (`make arm-check`):** Cross-compiles `probe.o` and `foundation_headers.o`, builds the direct-load QEMU ELF, and compiles the `ground-os` probe. The ELF is an emulator-only experimental image.
3. **Reproducibility checks (`tools/check-reproducibility.sh`):** Byte-for-byte comparison of clean-build `.o` outputs and the ELF using the same toolchain and checkout.
4. **Host memory tests (`make test`):** Exercise region validation, aligned bump allocation, and fixed-pool behavior without `ground-os/` dependencies.
5. **QEMU boot check (`tools/test-qemu-boot.sh`):** Boots the ELF directly with QEMU `virt` and checks its PL011 output and bounded memory self-test. This verifies only the emulator configuration.
6. **Emulator availability (`tools/check-emulator.sh`):** Verifies `qemu-system-aarch64` availability and the generic `virt` machine.
7. **Hardware testing:** Not yet performed. No S32G3 memory-map, MMU, boot, or hardware compatibility is claimed.
