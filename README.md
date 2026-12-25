# Drone Build

Experimental embedded operating systems and civilian survey monitoring research. No flight-ready software is provided.

Run `make test` for host tests and `make arm-check` for freestanding AArch64 compile checks. Run `sh tools/check-reproducibility.sh` for same-toolchain clean-build comparisons and `sh tools/check-emulator.sh` to verify QEMU availability. GCC, Clang, GNU Make and QEMU are development tools only. Guest boot tests are not yet implemented.

See docs/architecture.md and docs/roadmap.md.
