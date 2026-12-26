#!/bin/sh
set -eu

elf=build/drone-os/flightos-qemu-virt.elf
# Always rebuild: an ELF left by an earlier build must not stand in for this source.
# OPT and QEMU_MACHINE can be set in the environment.
make drone-os-kernel

output=$(mktemp)
normalized=$(mktemp)
trap 'rm -f "$output" "$normalized"' EXIT

status=0
timeout 10s qemu-system-aarch64 \
    -machine "${QEMU_MACHINE:-virt}" -cpu cortex-a53 -m 128M \
    -nographic -monitor none -serial stdio \
    -kernel "$elf" >"$output" 2>&1 || status=$?

cat "$output"
if [ "$status" -ne 0 ] && [ "$status" -ne 124 ]; then
    printf 'QEMU exited with status %s\n' "$status" >&2
    exit "$status"
fi

tr -d '\r' <"$output" >"$normalized"
for marker in \
    'FlightOS 0.8.0-dev' \
    'TARGET: qemu-virt-aarch64' \
    'EXC: OK' \
    'MEM: OK' \
    'TIMER: OK' \
    'IRQ REG: OK' \
    'SCHED: OK' \
    'IPC: OK' \
    'SVC: OK' \
    'TLM: OK' \
    'COMMS: OK' \
    'PCIE ENDPOINT MOCK: OK' \
    'PCIE ROOT MOCK: OK' \
    'PCIE MOCK: OK' \
    'USB MOCK: OK' \
    'MODEM MOCK: OK' \
    'LIVE: OK' \
    'BOOT: OK'
do
    if ! grep -F -x "$marker" "$normalized" >/dev/null; then
        printf 'Missing QEMU boot marker: %s\n' "$marker" >&2
        exit 1
    fi
done

# Require recurring samples from the actual foreground runtime after boot.
if grep -E 'EXC: UNHANDLED|LIVE: FAIL' "$normalized" >/dev/null; then
    exit 1
fi
awk '/^LIVE HEAP NS: 0x[0-9a-f]+ BYTES: 0x[0-9a-f]+$/ {
    if (length($4) != 18 || length($6) != 18 || $6 == "0x0000000000000000") exit 1
    stamp = "x" $4
    if (count && stamp <= previous) exit 1
    previous = stamp
    count++
} END { if (count < 2) exit 1 }' "$normalized"
