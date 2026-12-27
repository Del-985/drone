#!/bin/sh
set -eu

diagnostics=${DIAGNOSTICS:-1}
case "$diagnostics" in
    0) elf=build/drone-os/flightos-qemu-virt.elf; profile=normal ;;
    1) elf=build/drone-os-diagnostics/flightos-qemu-virt.elf; profile=diagnostics ;;
    *) echo 'DIAGNOSTICS must be 0 or 1' >&2; exit 1 ;;
esac
# Always rebuild: an ELF left by an earlier build must not stand in for this source.
# OPT and QEMU_MACHINE can be set in the environment.
make drone-os-kernel DIAGNOSTICS="$diagnostics"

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
    "FlightOS $(cat drone-os/VERSION)" \
    'TARGET: qemu-virt-aarch64' \
    "PROFILE: $profile" \
    'EXC: OK' \
    'MEM: OK' \
    'TIMER: OK' \
    'IRQ REG: OK' \
    'SCHED: OK' \
    'IPC: OK' \
    'SVC: OK' \
    'TLM: OK' \
    'LIVE: OK' \
    'BOOT: OK'
do
    if ! grep -F -x "$marker" "$normalized" >/dev/null; then
        printf 'Missing QEMU boot marker: %s\n' "$marker" >&2
        exit 1
    fi
done

# The normal kernel must not execute portable mock suites; the diagnostics
# kernel must execute all of them successfully.
if [ "$diagnostics" -eq 1 ]; then
    for marker in 'COMMS: OK' 'PCIE ENDPOINT MOCK: OK' 'PCIE ROOT MOCK: OK' \
        'PCIE MOCK: OK' 'USB MOCK: OK' 'MODEM MOCK: OK'; do
        grep -Fxq "$marker" "$normalized" || { echo "Missing diagnostic marker: $marker" >&2; exit 1; }
    done
else
    if grep -Eq '^(COMMS:|PCIE .*MOCK:|USB MOCK:|MODEM MOCK:)' "$normalized"; then
        echo 'Unexpected mock suite in normal boot' >&2
        exit 1
    fi
    # Verify absence from the image as well as from executed output.
    if strings "$elf" | grep -Eq 'PCIE .*MOCK:|USB MOCK:|MODEM MOCK:'; then
        echo 'Unexpected mock marker embedded in normal image' >&2
        exit 1
    fi
fi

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
