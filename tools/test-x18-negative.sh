#!/bin/sh
# Mutation test: prove the regular emulator boot check rejects an IRQ
# frame that fails to preserve x18. Never modify the checkout or its ELF.
set -eu
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
root=$(git rev-parse --show-toplevel)
git -C "$root" archive HEAD > "$scratch/source.tar"
mkdir "$scratch/source"
tar -xf "$scratch/source.tar" -C "$scratch/source"
cd "$scratch/source"

vectors=drone-os/arch/aarch64/exceptions.S
# Require exactly the intended mutation sites and keep the deliberate clobber.
save='    str x18, [sp, #160]'
restore='    ldr x18, [sp, #160]'
test "$(grep -Fxc "$save" "$vectors")" -eq 1
test "$(grep -Fxc "$restore" "$vectors")" -eq 1
test "$(grep -Fxc '    mov x18, xzr' "$vectors")" -eq 1
sed -i '/^    str x18, \[sp, #160\]$/d; /^    ldr x18, \[sp, #160\]$/d' "$vectors"
if grep -Fx "$save" "$vectors" || grep -Fx "$restore" "$vectors"; then
    echo 'Expected x18 mutation was not applied' >&2
    exit 1
fi

status=0
DIAGNOSTICS=1 OPT=-O2 QEMU_MACHINE=virt sh tools/test-qemu-boot.sh > "$scratch/boot.log" 2>&1 || status=$?
cat "$scratch/boot.log"
tr -d '\r' < "$scratch/boot.log" > "$scratch/normalized.log"
# Compile failures, unrelated boot faults, and generic timeouts are not passes.
test "$status" -eq 1
grep -Fxq 'EXC: OK' "$scratch/normalized.log"
grep -Fxq 'MEM: OK' "$scratch/normalized.log"
grep -Fxq 'IRQ REG: FAIL' "$scratch/normalized.log"
if grep -Eq '^IRQ REG: OK$|^BOOT: OK$|EXC: UNHANDLED' "$scratch/normalized.log"; then
    echo 'Unexpected successful boot or unrelated exception in negative control' >&2
    exit 1
fi
echo 'x18 negative control: missing preservation detected'
