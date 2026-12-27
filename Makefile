HOST_CXX ?= c++
ARM_CXX ?= aarch64-linux-gnu-g++
ARM_CC ?= aarch64-linux-gnu-gcc
OPT ?= -O0
DIAGNOSTICS ?= 0
ifeq ($(DIAGNOSTICS),0)
KERNEL_DIR := build/drone-os
else ifeq ($(DIAGNOSTICS),1)
KERNEL_DIR := build/drone-os-diagnostics
else
$(error DIAGNOSTICS must be 0 or 1)
endif
FLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Werror
FLIGHTOS_VERSION := $(shell cat drone-os/VERSION)
ARM_FLAGS := $(FLAGS) -ffreestanding -fno-exceptions -fno-rtti -mgeneral-regs-only -mstrict-align $(OPT)
.PHONY: all test test-sanitize arm-check drone-os drone-os-kernel ground-os clean
all: test
test:
	mkdir -p build
	sh tools/check-shared.sh $(HOST_CXX) $(FLAGS)
	$(HOST_CXX) $(FLAGS) -Ishared/include tests/smoke.cpp -o build/smoke
	./build/smoke
	$(HOST_CXX) $(FLAGS) -O2 -ffreestanding -fno-builtin -Ishared/include -c drone-os/kernel/runtime.cpp -o build/runtime-host.o
	$(HOST_CXX) $(FLAGS) -fno-builtin tests/runtime_memset_test.cpp build/runtime-host.o -o build/memset-test
	./build/memset-test
	$(HOST_CXX) $(FLAGS) -O2 -pthread -Ishared/include -Idrone-os tests/ipc_stress.cpp -o build/ipc-stress-host
	./build/ipc-stress-host
	$(HOST_CXX) $(FLAGS) -Ishared/include tests/protocol/protocol_test.cpp -o build/protocol-test
	./build/protocol-test tests/protocol/reference-frames-v2.txt
	$(HOST_CXX) $(FLAGS) -Ishared/include -Idrone-os tests/protocol_loss_test.cpp -o build/protocol-loss-test
	./build/protocol-loss-test
	$(HOST_CXX) $(FLAGS) -Ishared/include tests/landos_archive_test.cpp -o build/landos-archive-test
	./build/landos-archive-test tests/protocol/reference-frames-v2.txt
test-sanitize:
	mkdir -p build
	$(HOST_CXX) $(FLAGS) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Ishared/include tests/smoke.cpp -o build/smoke-asan
	./build/smoke-asan
	$(HOST_CXX) $(FLAGS) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Ishared/include tests/protocol/protocol_test.cpp -o build/protocol-asan
	./build/protocol-asan tests/protocol/reference-frames-v2.txt
	$(HOST_CXX) $(FLAGS) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Ishared/include -Idrone-os tests/protocol_loss_test.cpp -o build/protocol-loss-asan
	./build/protocol-loss-asan
	$(HOST_CXX) $(FLAGS) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Ishared/include tests/landos_archive_test.cpp -o build/landos-archive-asan
	./build/landos-archive-asan tests/protocol/reference-frames-v2.txt
	$(HOST_CXX) $(FLAGS) -O1 -g -fsanitize=thread -pthread -Ishared/include -Idrone-os tests/ipc_stress.cpp -o build/ipc-stress
	./build/ipc-stress
arm-check: drone-os ground-os drone-os-kernel
drone-os:
	mkdir -p build/drone-os
	sh tools/check-shared.sh $(ARM_CXX) $(ARM_FLAGS)
	$(ARM_CXX) $(ARM_FLAGS) -Ishared/include -c drone-os/kernel/probe.cpp -o build/drone-os/probe.o
	$(ARM_CXX) $(ARM_FLAGS) -Ishared/include -Idrone-os/include -Idrone-os -c drone-os/tests/foundation_headers_check.cpp -o build/drone-os/foundation_headers.o
drone-os-kernel:
	mkdir -p $(KERNEL_DIR)
	$(ARM_CC) -ffreestanding -DFLIGHTOS_DIAGNOSTICS=$(DIAGNOSTICS) -c drone-os/arch/aarch64/exceptions.S -o $(KERNEL_DIR)/exceptions.o
	$(ARM_CC) -ffreestanding -c drone-os/arch/aarch64/entry.S -o $(KERNEL_DIR)/entry.o
	$(ARM_CXX) $(ARM_FLAGS) -fno-pic -Ishared/include -Idrone-os/include -Idrone-os -DFLIGHTOS_DIAGNOSTICS=$(DIAGNOSTICS) -DFLIGHTOS_VERSION='"$(FLIGHTOS_VERSION)"' -c drone-os/kernel/kmain.cpp -o $(KERNEL_DIR)/kmain.o
	$(ARM_CXX) $(ARM_FLAGS) -fno-pic -Ishared/include -c drone-os/kernel/runtime.cpp -o $(KERNEL_DIR)/runtime.o
	$(ARM_CC) -nostdlib -static -Wl,--build-id=none -Wl,-T,drone-os/platform/qemu-virt/linker.ld -o $(KERNEL_DIR)/flightos-qemu-virt.elf $(KERNEL_DIR)/exceptions.o  $(KERNEL_DIR)/entry.o $(KERNEL_DIR)/kmain.o $(KERNEL_DIR)/runtime.o
ground-os:
	mkdir -p build/ground-os
	$(ARM_CXX) $(ARM_FLAGS) -Ishared/include -c ground-os/kernel/probe.cpp -o build/ground-os/probe.o
clean:
	rm -rf build
