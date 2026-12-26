HOST_CXX ?= c++
ARM_CXX ?= aarch64-linux-gnu-g++
ARM_CC ?= aarch64-linux-gnu-gcc
FLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Werror
FLIGHTOS_VERSION := $(shell cat drone-os/VERSION)
ARM_FLAGS := $(FLAGS) -ffreestanding -fno-exceptions -fno-rtti -mgeneral-regs-only -mstrict-align
.PHONY: all test arm-check drone-os drone-os-kernel ground-os clean
all: test
test:
	mkdir -p build
	$(HOST_CXX) $(FLAGS) -Ishared/include tests/smoke.cpp -o build/smoke
	./build/smoke
	$(HOST_CXX) $(FLAGS) -O2 -ffreestanding -fno-builtin -Ishared/include -c drone-os/kernel/runtime.cpp -o build/runtime-host.o
	$(HOST_CXX) $(FLAGS) -fno-builtin tests/runtime_memset_test.cpp build/runtime-host.o -o build/memset-test
	./build/memset-test
arm-check: drone-os ground-os drone-os-kernel
drone-os:
	mkdir -p build/drone-os
	$(ARM_CXX) $(ARM_FLAGS) -Ishared/include -c drone-os/kernel/probe.cpp -o build/drone-os/probe.o
	$(ARM_CXX) $(ARM_FLAGS) -Ishared/include -Idrone-os/include -Idrone-os -c drone-os/tests/foundation_headers_check.cpp -o build/drone-os/foundation_headers.o
drone-os-kernel:
	mkdir -p build/drone-os
	$(ARM_CC) -ffreestanding -c drone-os/arch/aarch64/exceptions.S -o build/drone-os/exceptions.o
	$(ARM_CC) -ffreestanding -c drone-os/arch/aarch64/entry.S -o build/drone-os/entry.o
	$(ARM_CXX) $(ARM_FLAGS) -fno-pic -Ishared/include -Idrone-os/include -Idrone-os -DFLIGHTOS_VERSION='"$(FLIGHTOS_VERSION)"' -c drone-os/kernel/kmain.cpp -o build/drone-os/kmain.o
	$(ARM_CXX) $(ARM_FLAGS) -fno-pic -Ishared/include -c drone-os/kernel/runtime.cpp -o build/drone-os/runtime.o
	$(ARM_CC) -nostdlib -static -Wl,--build-id=none -Wl,-T,drone-os/platform/qemu-virt/linker.ld -o build/drone-os/flightos-qemu-virt.elf build/drone-os/exceptions.o  build/drone-os/entry.o build/drone-os/kmain.o build/drone-os/runtime.o
ground-os:
	mkdir -p build/ground-os
	$(ARM_CXX) $(ARM_FLAGS) -Ishared/include -c ground-os/kernel/probe.cpp -o build/ground-os/probe.o
clean:
	rm -rf build
