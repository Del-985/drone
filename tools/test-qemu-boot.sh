#!/bin/sh
set -eu

elf=build/drone-os/flightos-qemu-virt.elf
if [ ! -f "$elf" ]; then
    make drone-os-kernel
fi

output=$(mktemp)
normalized=$(mktemp)
trap 'rm -f "$output" "$normalized"' EXIT

status=0
timeout 10s qemu-system-aarch64 \
    -machine virt -cpu cortex-a53 -m 128M \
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
    'SCHED: OK' \
    'IPC: OK' \
    'SVC: OK' \
    'TLM: OK' \
    'COMMS: OK' \
    'BOOT: OK'
do
    if ! grep -F -x "$marker" "$normalized" >/dev/null; then
        printf 'Missing QEMU boot marker: %s\n' "$marker" >&2
        exit 1
    fi
done
