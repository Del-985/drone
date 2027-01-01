#!/bin/bash
# One canonical verification sequence used by regular and agent CI.
set -euo pipefail
"$HOST_CXX" --version
"$ARM_CXX" --version
"$ARM_CC" --version
clang++ --version
qemu-system-aarch64 --version
python3 .github/scripts/test_agent_pipeline.py
make test
cpu=$(python3 -c 'import os; print(min(os.sched_getaffinity(0)))')
taskset -c "$cpu" ./build/ipc-stress-host
make clean
make test HOST_CXX=clang++
make arm-check
sh tools/check-reproducibility.sh
make test-sanitize
for diagnostics in 0 1; do
  for opt in -O0 -O2 -Os; do
    for machine in virt virt,virtualization=on; do
      DIAGNOSTICS=$diagnostics OPT=$opt QEMU_MACHINE=$machine sh tools/test-qemu-boot.sh
    done
  done
done
sh tools/test-x18-negative.sh
sh tools/check-emulator.sh
