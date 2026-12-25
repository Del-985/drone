#include "checked_math.hpp"
#include "version.hpp"
#include "drivers/pl011_uart.hpp"
#include "memory/bump_allocator.hpp"
#include "memory/fixed_pool.hpp"
#include "memory/region_map.hpp"

static_assert(foundation::major == 0 && foundation::minor == 2);
static_assert(foundation::checked_add(1, 2).ok());

extern "C" foundation::u8 _kernel_start[];
extern "C" foundation::u8 _kernel_end[];
extern "C" foundation::u8 _stack_bottom[];
extern "C" foundation::u8 _stack_top[];
extern "C" foundation::u8 _heap_start[];
extern "C" foundation::u8 _heap_end[];

namespace {

constexpr char pl011_name[] = "QEMU virt PL011 UART0";
constexpr char kernel_name[] = "kernel image";
constexpr char stack_name[] = "kernel stack";
constexpr char heap_name[] = "kernel heap";

flightos::memory::MemoryRegion region_table[4]{};

foundation::u64 address_of(const foundation::u8* symbol) noexcept {
    return static_cast<foundation::u64>(reinterpret_cast<uintptr_t>(symbol));
}

bool memory_self_test() noexcept {
    using flightos::memory::BumpAllocator;
    using flightos::memory::FixedPool;
    using flightos::memory::MemoryRegion;
    using flightos::memory::RegionKind;

    const foundation::u64 kernel_start = address_of(_kernel_start);
    const foundation::u64 kernel_end = address_of(_kernel_end);
    const foundation::u64 stack_start = address_of(_stack_bottom);
    const foundation::u64 stack_end = address_of(_stack_top);
    const foundation::u64 heap_start = address_of(_heap_start);
    const foundation::u64 heap_end = address_of(_heap_end);
    if (kernel_end <= kernel_start || stack_end <= stack_start || heap_end <= heap_start) {
        return false;
    }

    // The map and arena symbols describe QEMU virt only, not S32G3 memory or MMU mappings.
    region_table[0].base = 0x09000000;
    region_table[0].size = 0x1000;
    region_table[0].kind = RegionKind::mmio;
    region_table[0].name = {pl011_name, sizeof(pl011_name) - 1};
    region_table[1].base = kernel_start;
    region_table[1].size = kernel_end - kernel_start;
    region_table[1].kind = RegionKind::kernel_image;
    region_table[1].name = {kernel_name, sizeof(kernel_name) - 1};
    region_table[2].base = stack_start;
    region_table[2].size = stack_end - stack_start;
    region_table[2].kind = RegionKind::stack;
    region_table[2].name = {stack_name, sizeof(stack_name) - 1};
    region_table[3].base = heap_start;
    region_table[3].size = heap_end - heap_start;
    region_table[3].kind = RegionKind::heap;
    region_table[3].name = {heap_name, sizeof(heap_name) - 1};
    if (!flightos::memory::region_map_valid(region_table, 4)) {
        return false;
    }

    const foundation::usize heap_capacity =
        static_cast<foundation::usize>(heap_end - heap_start);
    BumpAllocator arena(_heap_start, heap_capacity);
    const auto first = arena.allocate(32, 16);
    const auto second = arena.allocate(64, 64);
    if (!first.ok() || !second.ok() ||
        reinterpret_cast<uintptr_t>(first.value) % 16 != 0 ||
        reinterpret_cast<uintptr_t>(second.value) % 64 != 0 ||
        arena.used() + arena.remaining() != arena.capacity()) {
        return false;
    }
    arena.reset();
    if (arena.used() != 0 || !arena.allocate(64, 16).ok()) {
        return false;
    }

    FixedPool<64, 8> pool{};
    foundation::Result<void*> blocks[8];
    for (foundation::usize index = 0; index < 8; ++index) {
        blocks[index] = pool.allocate();
        if (!blocks[index].ok()) {
            return false;
        }
    }
    if (pool.allocate().status != foundation::Status::insufficient_space ||
        pool.in_use() != pool.capacity()) {
        return false;
    }
    void* reusable = blocks[0].value;
    if (pool.deallocate(reusable) != foundation::Status::ok) {
        return false;
    }
    const auto reused = pool.allocate();
    if (!reused.ok() || reused.value != reusable ||
        pool.deallocate(reused.value) != foundation::Status::ok) {
        return false;
    }
    for (foundation::usize index = 1; index < 8; ++index) {
        if (pool.deallocate(blocks[index].value) != foundation::Status::ok) {
            return false;
        }
    }
    return pool.in_use() == 0 && pool.available() == pool.capacity();
}

void halt() noexcept {
    for (;;) {
        asm volatile("wfe");
    }
}

}

extern "C" void flightos_kernel_main() {
    using flightos::platform::qemu_virt::write_cstr;

    write_cstr("FlightOS 0.4.0-dev\n");
    write_cstr("TARGET: qemu-virt-aarch64\n");
    if (!memory_self_test()) {
        write_cstr("MEM: FAIL\n");
        halt();
    }
    write_cstr("MEM: OK\n");
    write_cstr("BOOT: OK\n");
    halt();
}
