#!/bin/sh
# shared/ must not depend on either operating system: compile every header from
# a copy of shared/include alone. Usage: check-shared.sh <compiler> [flags...]
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -R shared/include "$tmp/include"
cd "$tmp"
for header in $(cd include && find . -name '*.hpp' | sed 's|^\./||' | sort); do
    printf '#include "%s"\n' "$header" > one.cpp
    "$@" -Iinclude -fsyntax-only one.cpp || { echo "shared header is not self-contained: $header" >&2; exit 1; }
done
