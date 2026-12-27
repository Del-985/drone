# Changelog

All notable changes to this repository are recorded here. Documentation tracks verified implementation state only.

## [Unreleased] - Shared protocol foundation

- Add shared validated typed decoding and a bounded LandOS offline latest-record store generated from the same field list and state as FlightOS. Preserve per-field timestamps, validity, and receipt state. Test all 260 pinned frames and producer-to-store ingestion.

- Add opt-in additive offline schema compatibility with distinct skipped-field and skipped-field-with-gap outcomes, preserving strict default validation and the v2 wire format.

- Move the offline wire protocol and typed dictionary to shared/include/protocol while retaining FlightOS compatibility headers and recorder/IPC ownership.
- Pin serialized enum values and 260 pre-migration reference frames, including every field and validity state. Check that shared headers compile without either OS.
- Add LandOS read-only offline archive reader and a simulated FlightOS-to-LandOS compatibility test. Released LandOS version unchanged.
- No wire format or schema revision changes.

## [0.8.0] - Experimental software milestone

- Fresh offline receive sessions flag a gap before their first accepted record; late joining is explicit.
- Split normal and diagnostic QEMU images, retaining intrinsic boot self-tests and excluding portable mock suites from the normal image.
- Retain documented FN990 registration modes 0–2; unconfirmed HP identity remains unsupported.
- Both profiles are tested across optimization levels and initial exception levels; no physical hardware or operational qualification is claimed.

- Preserve fragmented AT lines across command boundaries; lines already in progress while idle cannot become the next command's response.
- Yield in the IPC stress observer; add a single-logical-CPU regression to CI.

Revisions to Claude’s initial audit series against 3a87200. QEMU-only boot changes; no physical hardware verification. See docs/audit-remediation.md.

- Fixed the GCC build of the PCIe code and MSI setup on functions with fewer than 32 vectors.
- Full-channel backpressure does not consume a sequence; an explicit permanent discard does. `MessageChannel` uses a single-producer/single-consumer acquire/release ring and bounded observer metrics.
- Full-ring send refusals are counted separately from permanent drops (saturating, retry attempts rather than distinct records). Stress covers both polling and retry, with 200,000 messages each.
- Added an isolated x18 negative-control boot test to CI, requiring the explicit register-failure marker.
- The IRQ stub preserves `x18`; boot accepts EL2 or EL1 and checks alignment; `EXC: OK` now tests an exception.
- Stopped service slots and completed task slots are reusable only after in-flight callbacks return. IDs exhaust instead of wrapping.
- CI adds compiler-version coverage (explicit GCC 13), optimized EL1/EL2 boots, per-build ELF regeneration and sanitizers. Corrected modem and error-code notes.

## [0.8.0-dev] - Offline communications experiments

Completed the scoped, mock-tested direct PCIe endpoint software path: configuration writes; BAR sizing, assignment and separate outbound memory aperture; MSI/MSI-X setup and 32-vector DesignWare receiver; gated bus mastering; streaming DMA buffer ownership; verified teardown and quarantine. Added host/QEMU endpoint tests and [audit handoff](docs/pcie-audit.md). No physical board backend, GIC/SMMU wiring or modem MHI implementation.

Added a mock-tested S32G3 root-port session: quiescent root setup, bus numbering, bounded LTSSM training and post-link settling, serialized outbound Type-0 iATU configuration transactions, cleanup and quarantine. Board-specific clocks/SerDes, fault-aware physical MMIO, actual DMA mappings and modem MHI remain unimplemented.

Selected PCIe as the primary FN990A40 interface, retaining USB as intended fallback. Added read-only direct PCIe discovery, BAR/capability inspection, memory-window allocation planning, provisional S32G3 resources/Type-0 routing, and host/QEMU mock tests. No physical PCIe access, bus mastering, MHI or fallback mode switching yet.

Added bounded USB 2.0 high-speed enumeration, descriptor parsing, EHCI endpoint-zero queue-head/qTD construction and completion decoding, S32G3 USB resource metadata, and host/QEMU mock tests. Physical MMIO, PHY, DMA activation and modem binding remain pending.

Added a transport-independent FN990A40 read-only AT commissioning probe with bounded response parsing, model verification, timeout/error handling, typed registration and SIM observations, firmware telemetry adapter, and mock tests.

Added typed kernel diagnostic producers and live QEMU serial heap sampling with monotonic counter timestamps. Hardware-dependent records remain unavailable.

Rebuilt the offline dictionary with typed fields, bounded identifiers, explicit validity, and version-2 wire validation. Expanded schema revision 3 to 52 fields across nine categories, including signed fixed-point temperature, bounded percentages, and typed inspection, update, and fault outcomes. Version-1 frames are rejected. Added freestanding kernel memset and memcpy to support compiler-generated aggregate initialization. Enabled strict-alignment AArch64 code generation after QEMU reported a data alignment fault during telemetry self-tests.

Added fixed-size offline record frames, CRC validation, per-stream sequence checks and host and QEMU self-tests. No modem or live transport.

## [0.7.0-dev] - 2026-12-25 (Offline Telemetry Architecture)

### Added
- `drone-os/diagnostics/offline_recorder.hpp`: endian-explicit 20-byte fixed wire encoding over `flightos::ipc::MessageChannel`, validated against the 100-field `flightos::offline::dictionary`.
- `drone-os/tests/offline_recorder_test.hpp`: host unit tests wired into `tests/smoke.cpp`.
- `kmain.cpp` `.bss` self-test emitting `TLM: OK`.

### Fixed
- Root-cause fix in `Makefile` (`a086c0b`): added `-mgeneral-regs-only` to `ARM_FLAGS` after `EXC: UNHANDLED` (`ESR: 0x1fe00000`) caught GCC emitting FP/SIMD instructions while `CPACR_EL1.FPEN` is disabled at EL1 reset.

### Verification
- Verified by `Build checks` #59 (`a086c0b`, 54s); `ground-os/` untouched at `0.1.0`.

## [0.6.0-dev] - 2026-12-25 (System Interfaces)

### Added
- `drone-os/ipc/message_channel.hpp`: bounded SPSC ring channel with monotonic sequence numbers and drop counter, zero heap/libc calls.
- `drone-os/services/service_registry.hpp`: fixed-capacity service registry with explicit `Status`/`Result` contracts and name lookup.
- `drone-os/tests/system_interfaces_test.hpp`: host unit tests wired into `tests/smoke.cpp`.
- BSS self-tests in `kmain.cpp` emitting `IPC: OK` and `SVC: OK`.

### Verification
- Verified by `Build checks` #47 (`9ced7f6`, 43s); `ground-os/` untouched at `0.1.0`.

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
