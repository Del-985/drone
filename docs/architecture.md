# Architecture

## Operating System Separation

The repository contains two independent experimental operating systems sharing only architecture-independent utilities and platform-independent protocol contracts under `shared/include/`. `shared/` depends on neither OS. Neither OS may import the other's kernel or internal headers.

- **FlightOS (`drone-os/`):** Experimental onboard operating system. Experimental software milestone: `0.8.0`. The initial kernel image and memory layout are specific to QEMU `virt` testing.
- **LandOS (`ground-os/`):** Independent ground monitoring operating system. Development resumed for read-only offline protocol compatibility. Released version remains `0.1.0`.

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

- `drone-os/arch/aarch64/entry.S` provides a primary-core startup entry, parks secondary cores, masks asynchronous exceptions, accepts EL1 or EL2 entry (EL3 parks), selects SP_EL1, enables alignment trapping, initializes the stack and `.bss`, then calls the kernel entry. This is QEMU-only.
- `drone-os/platform/qemu-virt/linker.ld` lays out a direct-load ELF at `0x40000000` for QEMU `virt` only.
- `drone-os/drivers/pl011_uart.hpp` provides minimal polling output for QEMU `virt` PL011 UART0 at `0x09000000` only.
- `make arm-check` builds the normal `build/drone-os/flightos-qemu-virt.elf`. `make drone-os-kernel DIAGNOSTICS=1` builds `build/drone-os-diagnostics/flightos-qemu-virt.elf`, including portable mock suites. The boot script defaults to diagnostics; set `DIAGNOSTICS=0` to test the normal image. Both images run intrinsic kernel self-tests; only diagnostics deliberately clobbers x18 inside the IRQ stub to exercise preservation.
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
- **Telemetry distinction:** The current schema revision 3 contains 52 typed offline administrative, diagnostic and maintenance fields in nine categories, defined in `shared/include/protocol/offline_fields.def` and exposed by `protocol/offline_dictionary.hpp`. Values may have explicit validity, units and bounded types. It does **not** represent live flight telemetry.

## Verification Tiers

1. **Host testing (`make test`):** Compiles and runs C++20 tests on the host using GCC and Clang (including offline producer/consumer compatibility across FlightOS and LandOS).
2. **AArch64 compile checks (`make arm-check`):** Cross-compiles `probe.o` and `foundation_headers.o`, builds the direct-load QEMU ELF, and compiles the `ground-os` probe. The ELF is an emulator-only experimental image.
3. **Reproducibility checks (`tools/check-reproducibility.sh`):** Byte-for-byte comparison of clean-build `.o` outputs and the ELF using the same toolchain and checkout.
4. **Host memory tests (`make test`):** Exercise region validation, aligned bump allocation, and fixed-pool behavior without `ground-os/` dependencies.
5. **QEMU boot check (`tools/test-qemu-boot.sh`):** Boots the ELF directly with QEMU `virt` and checks PL011 output and boot self-tests, including a designated synchronous breakpoint and timed IRQ register preservation. CI rebuilds both profiles and tests EL1 and EL2 at -O0, -O2 and -Os. This verifies only the emulator configuration.
6. **Emulator availability (`tools/check-emulator.sh`):** Verifies `qemu-system-aarch64` availability and the generic `virt` machine.
7. **Hardware testing:** Not yet performed. No S32G3 memory-map, MMU, boot, or hardware compatibility is claimed.

## Communications Hardware Candidate (`0.8.0`)

Verified from FCC ID `RI7FN990A40` filing (`https://fccid.io/RI7FN990A40/User-Manual/User-Manual-8494474`): **Telit Cinterion FN990 Family Hardware Design Guide**, `1VV0301752 Rev 12` (`2025-07-14`, 80 pages, FCC Document ID `8494474`, SHA-256 `62d3d7c3c095d1bd9985bca2a2a15014bc01dcf1effe6fc6a490ae55214fdcae`).

- **Module:** Telit Cinterion `FN990A40`, M.2 3052 (`52 × 30 × 2.25 mm`, `8.2 g`), 5G NR Sub-6 (FR1) / LTE / WCDMA + GNSS.
- **Host interfaces:** **USB 3.1 Gen 2** or **PCIe Gen 3** (selected via `Pin 20: USB_PCIE_SWITCH`, 1.8 V). No standalone UART data bus is provided in the host interface switch table; direct freestanding FlightOS integration requires a USB or PCIe host stack (or an intermediate bridge during early experiments).
- **Auxiliary / control:** `I2C`, `I2S`, `2× USIM` (`1.8 V / 2.95 V`) + optional `eSIM`, `FULL_CARD_POWER_OFF_N` (pin 6), `SYS_RESIN_N` (pin 67), `W_DISABLE_N`, `WAKE_ON_WAN_N`, `LED`. `I2S` is an alternate function of the TGPIO pins. `DPR` is listed but not yet available (Rev 12, section 7.3.5.4).
- **Power:** `VPH_PWR` nominal `3.3 V` (`3.135–4.4 V`), max `30 mV` ripple, `3.3 V @ 4 A` peak budget. Typical currents: `35 mA` idle (USB), `< 3 mA` airplane, `1000 mA` single-carrier LTE (`1450 mA` in the documented 7DLCA configuration), `900–2000 mA` 5G NSA, up to `2400–2600 mA` peak on `n41` PC2/PC1.5.
- **RF & GNSS:** `4× MHF-4` cellular ports (`ANT 0–3`) + `1× MHF-4` dedicated GNSS port (`ANT 4`, `50 Ω`, `3.1 V` active bias; GPS/GLONASS/BeiDou/Galileo `1559–1606 MHz`). Full pin-by-pin table (p. 20) and `ANT 1–3` per-band mappings remain to be reviewed before hardware layout.
- **Operating temperature:** `-20°C to +55°C` (3GPP compliant, full functionality); `-40°C to +85°C` (full cellular with slight deviations; GNSS affected below `-30°C`).
- **Protocol implications (`0.8.0`):** Design framing as a **transport-agnostic, packet-switched, MTU-safe** protocol with sequence numbers, integrity checks, and bounded loss/jitter/handover handling. A single cellular modem cannot meet the aspirational `99.999%` availability target alone; keep the link layer ready for redundant transports.
- **Regulatory caveat:** FCC Single Modular Approval (`47 CFR Parts 2, 15, 22, 24, 27, 90, 96`) covers OEM **mobile stand-alone** integration only (20 cm minimum separation, no co-location without additional testing). It does **not** authorize airborne cellular operation.
