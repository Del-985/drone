#!/bin/sh
set -eu
first=$(mktemp -d)
trap 'rm -rf "$first"' EXIT
make clean
make arm-check
cp build/drone-os/probe.o "$first/drone.o"
cp build/ground-os/probe.o "$first/ground.o"
make clean
make arm-check
cmp "$first/drone.o" build/drone-os/probe.o
cmp "$first/ground.o" build/ground-os/probe.o
