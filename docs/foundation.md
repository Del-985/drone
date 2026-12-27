# Shared Foundation (`0.2.0`)

Portable, dependency-free C++20 header-only utilities under `shared/include/` shared by independent OS components without dynamic allocation, exceptions, or RTTI.

## Modules

- `types.hpp` — Fixed-width integer aliases (`u8`, `u16`, `u32`, `u64`, `usize`) with `static_assert` size checks.
- `status.hpp` — Explicit `Status` error enum (`ok`, `invalid_argument`, `out_of_range`, `insufficient_space`).
- `result.hpp` — `Result<T>` status/value wrapper with `ok()`.
- `checked_math.hpp` — Overflow-checked `constexpr` `checked_add` and `checked_multiply` for `u64`.
- `fixed_array.hpp` — Bounds-checked `FixedArray<T, N>` for non-zero capacity (`N > 0`).
- `text_view.hpp` — Borrowed non-owning `TextView` with `valid()` and `equal()`.
- `version.hpp` — `foundation::{major = 0, minor = 2, patch = 0}`.

`shared/include/protocol/` holds the platform-independent [offline protocol](offline-frames.md). `tools/check-shared.sh` compiles every shared header without either OS tree.

`shared/src/` currently contains no compiled source files (`.gitkeep` only).

## Version Alignment

- Root `VERSION`: `0.8.0` (experimental FlightOS software milestone)
- FlightOS `drone-os/VERSION`: `0.8.0`
- LandOS `ground-os/VERSION`: `0.1.0` (suspended / untouched)
- `shared/include/version.hpp`: `0.2.0`

## Verification Status

- **Host tests (`make test`):** Verified passing on GCC and Clang in GitHub Actions CI through commit `2602ff9` (run #15). Host tests cover bounds, overflow, zero-capacity constraints, and invalid text views, and are decoupled from suspended `ground-os/` tests.
- **Freestanding AArch64 compile check (`make arm-check`):** `drone-os/tests/foundation_headers_check.cpp` compiles all 7 `shared/include/` headers and all 5 `drone-os/include/` offline headers under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -ffreestanding -fno-exceptions -fno-rtti`.
- The foundation is used by FlightOS's `0.4.0-dev` kernel, whose direct-load ELF and PL011 output are specific to QEMU `virt`; no NXP S32G-VNP-RDB3 boot compatibility or hardware execution is claimed.
- FlightOS `0.4.0-dev` adds standalone memory-region, bump-allocator, and fixed-pool headers without changing the shared foundation API.
- **QEMU / Hardware:** Not applicable to header-only utilities; no guest boot or hardware execution is claimed.
