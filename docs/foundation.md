# Shared Foundation (`0.2.0-dev`)

Portable, dependency-free C++20 header-only utilities under `shared/include/` shared by independent OS components without dynamic allocation, exceptions, or RTTI.

## Modules

- `types.hpp` — Fixed-width integer aliases (`u8`, `u16`, `u32`, `u64`, `usize`) with `static_assert` size checks.
- `status.hpp` — Explicit `Status` error enum (`ok`, `invalid_argument`, `out_of_range`, `insufficient_space`).
- `result.hpp` — `Result<T>` status/value wrapper with `ok()`.
- `checked_math.hpp` — Overflow-checked `constexpr` `checked_add` and `checked_multiply` for `u64`.
- `fixed_array.hpp` — Bounds-checked `FixedArray<T, N>` for non-zero capacity (`N > 0`).
- `text_view.hpp` — Borrowed non-owning `TextView` with `valid()` and `equal()`.
- `version.hpp` — `foundation::{major = 0, minor = 2, patch = 0}`.

`shared/src/` currently contains no compiled source files (`.gitkeep` only).

## Version Alignment

- Root `VERSION`: `0.2.0-dev`
- FlightOS `drone-os/VERSION`: `0.2.0-dev`
- LandOS `ground-os/VERSION`: `0.1.0` (suspended / untouched)
- `shared/include/version.hpp`: `0.2.0`

## Verification Status

- **Host tests (`make test`):** Verified passing on GCC and Clang in GitHub Actions CI (14/14 runs through commit `f07c617`). Host tests cover bounds, overflow, zero-capacity constraints, and invalid text views, and are now decoupled from suspended `ground-os/` tests.
- **Freestanding AArch64 compile check (`make arm-check`):** `drone-os/tests/foundation_headers_check.cpp` compiles all 7 `shared/include/` headers and all 5 `drone-os/include/` offline headers under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -ffreestanding -fno-exceptions -fno-rtti`. Requires CI verification after commit.
- **QEMU / Hardware:** Not applicable to header-only utilities; no guest boot or hardware execution is claimed.
