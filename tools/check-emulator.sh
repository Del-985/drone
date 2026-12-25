#!/bin/sh
set -eu
qemu-system-aarch64 --version
qemu-system-aarch64 -machine help | grep -E '^virt[[:space:]]'
