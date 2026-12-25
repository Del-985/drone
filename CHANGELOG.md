# Changelog

All notable changes to this repository are recorded here. Documentation tracks verified implementation state only.

## [0.5.0-dev] - 2026-12-25 (Execution Architecture)

### Added
- `drone-os/arch/aarch64/exceptions.S`: 2 KiB-aligned EL1 vector table, IRQ save/restore, `flightos_install_vectors`, `flightos_enable_irq`, and `flightos_disable_irq`.
- `drone-os/drivers/qemu_virt_irq.hpp`: QEMU `virt` GICv2 and non-secure physical timer (PPI 14 / INTID 30).
- `drone-os/scheduler/cooperative_scheduler.hpp` and `drone-os/tests/scheduler_test.hpp`: deterministic bounded round-robin scheduler and host unit tests.
- `ESR/ELR/FAR` hex diagnostics in `flightos_exception_handler`.

### Notes
- Verified gotcha: with MMU off on AArch64 (Device-nGnRnE memory), GCC stack aggregate zero-initialization can trigger alignment faults; placing the test scheduler in `.bss` (zeroed by `entry.S`) resolved the fault cleanly.

### Verification
- Verified by `Build checks` #34 (`466cf2b`, 48s); `ground-os/` untouched at `0.1.0`.

## [0.4.0-dev] - 2026-12-25 (Experimental Memory Architecture)

### Added
- Added a checked static memory-region map, bounded aligned bump allocator, and bitmap-backed fixed-block pool using only the shared foundation primitives.
- Added host tests for valid/invalid regions, overlap boundaries, allocator alignment/exhaustion/reset, and pool allocation/reuse/rejection cases.
- Extended the freestanding header check and QEMU `virt` boot self-test to validate the linker-defined kernel, stack, heap, and PL011 regions and exercise both allocators.
- Reserved a 64 KiB static arena in the QEMU `virt` linker layout and added the `MEM: OK` boot marker.

### Changed
- Bumped root `VERSION` and `drone-os/VERSION` to `0.4.0-dev`; kept the shared foundation at `0.2.0` and LandOS at `0.1.0`.
- Marked `0.3.0` complete at commit `97e7361` / CI run #16 and `0.4.0-dev` active.
- Updated the QEMU boot smoke test to require the memory self-test marker.

### Scope
- Region, heap, stack, and MMIO addresses are for QEMU `virt` only. No MMU/page tables or NXP S32G-VNP-RDB3 memory-map integration is implemented or claimed.

### Verification
- Run `make test`, `make arm-check`, `sh tools/check-reproducibility.sh`, and `sh tools/test-qemu-boot.sh`.

## [0.3.0-dev] - 2026-12-25 (QEMU Experimental Kernel Foundation)

### Added
- Added an AArch64 startup entry, QEMU `virt` linker layout, minimal QEMU PL011 UART output, and a kernel entry that prints the `0.3.0-dev` boot banner.
- Added a direct ELF boot smoke test for QEMU `virt` and included the ELF in clean-build reproducibility checks and GitHub Actions.

### Changed
- Bumped root `VERSION` and `drone-os/VERSION` to `0.3.0-dev`; retained the shared foundation at `0.2.0` and LandOS at `0.1.0`.
- Marked the `0.2.0` shared foundation complete at commit `2602ff9` / CI run #15 and the experimental kernel foundation active.
- Documented that QEMU `virt` execution does not establish NXP S32G-VNP-RDB3 compatibility. S32G3 boot support and physical execution remain unimplemented and unverified.

### Verification
- Run `make arm-check`, `sh tools/check-reproducibility.sh`, and `sh tools/test-qemu-boot.sh` for the cross-build, repeatability, and QEMU boot checks.
- The QEMU ELF is loaded directly with QEMU `-kernel`; no custom bootloader is introduced.

## [0.2.0-dev] - 2026-12-25 (Corrective Baseline Alignment)

### Changed
- Reset root `VERSION` and `drone-os/VERSION` from `0.3.0-dev` to `0.2.0-dev` to match actual repository maturity (no executable kernel exists yet). Left `ground-os/VERSION` untouched at `0.1.0`.
- Updated `Makefile` `drone-os` target to cross-compile `drone-os/tests/foundation_headers_check.cpp` under freestanding AArch64 flags (`-ffreestanding -fno-exceptions -fno-rtti`), covering all 7 `shared/include/` headers and all 5 `drone-os/include/` offline headers.
- Updated `tools/check-reproducibility.sh` to verify byte-for-byte reproducibility of `build/drone-os/foundation_headers.o` alongside `probe.o`.
- Decoupled host test runner `tests/smoke.cpp` from suspended LandOS (`ground-os/tests/diagnostic_history_test.hpp`) without modifying `ground-os/`.
- Updated `README.md`, `docs/roadmap.md`, `docs/foundation.md`, and `docs/architecture.md` to adopt FlightOS/LandOS naming, record the NXP S32G-VNP-RDB3 target, record the canceled custom bootloader decision, adopt the revised `0.1.0`–`1.0.0` experimental roadmap, and remove stale claims.

### Added
- `drone-os/tests/foundation_headers_check.cpp` freestanding header compilation check.
- `CHANGELOG.md`.

### Notes
- Prior commit `f07c61788c77dd17cb7ae905e8854be36f45b7ed` passed all 14 GitHub Actions `Build checks` runs on `main`.
- Existing offline diagnostic/telemetry headers under `drone-os/include/` (including the 100 initialized offline counters) are preserved intact and deferred under the revised roadmap (`0.7.0`).

## [0.1.0] - 2026-12-25

### Added
- Initial experimental OS repository layout, `Makefile`, GitHub Actions CI (`Build checks`), host smoke test, AArch64 `probe.o` cross-compilation checks, reproducibility check, and QEMU availability check.
- Note: Commit `0b8d3c6a4da406d9403060a2a8a8c0329a6e5a78` reset tracked files, replacing earlier July 2025 C files.
