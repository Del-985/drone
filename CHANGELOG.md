# Changelog

All notable changes to this repository are recorded here. Documentation tracks verified implementation state only.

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
