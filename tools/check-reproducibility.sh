#!/bin/sh
set -eu
first=$(mktemp -d)
trap 'rm -rf "$first"' EXIT
make clean
make arm-check
cp build/drone-os/probe.o "$first/drone.o"
cp build/drone-os/foundation_headers.o "$first/drone_headers.o"
cp build/drone-os/flightos-qemu-virt.elf "$first/flightos-qemu-virt.elf"
cp build/ground-os/probe.o "$first/ground.o"
make clean
make arm-check
cmp "$first/drone.o" build/drone-os/probe.o
cmp "$first/drone_headers.o" build/drone-os/foundation_headers.o
cmp "$first/flightos-qemu-virt.elf" build/drone-os/flightos-qemu-virt.elf
cmp "$first/ground.o" build/ground-os/probe.o
