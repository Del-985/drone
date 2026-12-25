#pragma once

#include <stdint.h>

#include "../memory/bump_allocator.hpp"
#include "../memory/fixed_pool.hpp"
#include "../memory/region_map.hpp"

namespace flightos::tests {

inline bool region_map_test() {
    using flightos::memory::MemoryRegion;
    using flightos::memory::RegionKind;

    constexpr MemoryRegion first{0x1000, 0x100, RegionKind::ram, {"first", 5}};
    constexpr MemoryRegion touching{0x1100, 0x20, RegionKind::mmio, {"edge", 4}};
    constexpr MemoryRegion partial{0x10f0, 0x20, RegionKind::reserved, {"partial", 7}};
    constexpr MemoryRegion nested{0x1020, 0x10, RegionKind::stack, {"nested", 6}};
    constexpr MemoryRegion zero_size{0x2000, 0, RegionKind::heap, {"zero", 4}};
    constexpr MemoryRegion overflow{
        UINT64_MAX - 3, 8, RegionKind::ram, {"overflow", 8}};
    constexpr MemoryRegion valid_map[] = {
        first,
        touching,
    };
    constexpr MemoryRegion overlapping_map[] = {
        first,
        partial,
    };

    return flightos::memory::region_valid(first) &&
        !flightos::memory::region_valid(zero_size) &&
        !flightos::memory::region_valid(overflow) &&
        !flightos::memory::regions_overlap(first, touching) &&
        flightos::memory::regions_overlap(first, partial) &&
        flightos::memory::regions_overlap(first, nested) &&
        !flightos::memory::regions_overlap(first, overflow) &&
        flightos::memory::region_map_valid(valid_map, 2) &&
        !flightos::memory::region_map_valid(overlapping_map, 2) &&
        !flightos::memory::region_map_valid(&zero_size, 1) &&
        flightos::memory::region_map_valid(nullptr, 0) &&
        !flightos::memory::region_map_valid(nullptr, 1) &&
        first.kind == RegionKind::ram &&
        first.name.size == 5;
}

inline bool bump_allocator_test() {
    using foundation::Status;
    using flightos::memory::BumpAllocator;

    alignas(64) foundation::u8 storage[256]{};
    BumpAllocator allocator(storage + 1, sizeof(storage) - 1);
    const auto allocation_8 = allocator.allocate(8, 8);
    const auto allocation_16 = allocator.allocate(16, 16);
    const auto allocation_64 = allocator.allocate(8, 64);
    if (!allocation_8.ok() || !allocation_16.ok() || !allocation_64.ok()) {
        return false;
    }
    if (reinterpret_cast<uintptr_t>(allocation_8.value) % 8 != 0 ||
        reinterpret_cast<uintptr_t>(allocation_16.value) % 16 != 0 ||
        reinterpret_cast<uintptr_t>(allocation_64.value) % 64 != 0 ||
        allocator.used() == 0 || allocator.remaining() + allocator.used() != allocator.capacity()) {
        return false;
    }

    foundation::u8 exact_storage[16]{};
    BumpAllocator exact(exact_storage, sizeof(exact_storage));
    if (!exact.allocate(16, 1).ok() ||
        exact.allocate(1, 1).status != Status::insufficient_space ||
        exact.used() != exact.capacity()) {
        return false;
    }
    exact.reset();
    if (exact.used() != 0 || exact.remaining() != sizeof(exact_storage) ||
        !exact.allocate(16, 1).ok()) {
        return false;
    }

    BumpAllocator invalid(storage, sizeof(storage));
    BumpAllocator null_buffer(nullptr, sizeof(storage));
    BumpAllocator overflow(storage, static_cast<foundation::usize>(-1));
    return invalid.allocate(0, 1).status == Status::invalid_argument &&
        invalid.allocate(1, 0).status == Status::invalid_argument &&
        invalid.allocate(1, 3).status == Status::invalid_argument &&
        null_buffer.allocate(1, 1).status == Status::invalid_argument &&
        overflow.allocate(1, 1).status == Status::out_of_range;
}

inline bool fixed_pool_test() {
    using foundation::Status;
    flightos::memory::FixedPool<16, 4> pool{};
    foundation::Result<void*> blocks[4]{};

    if (pool.capacity() != 4 || pool.in_use() != 0 || pool.available() != 4) {
        return false;
    }
    for (foundation::usize index = 0; index < 4; ++index) {
        blocks[index] = pool.allocate();
        if (!blocks[index].ok()) {
            return false;
        }
    }
    if (pool.in_use() != 4 || pool.available() != 0 ||
        pool.allocate().status != Status::insufficient_space) {
        return false;
    }

    foundation::u8 foreign[16]{};
    if (pool.deallocate(nullptr) != Status::invalid_argument ||
        pool.deallocate(foreign) != Status::invalid_argument ||
        pool.deallocate(static_cast<foundation::u8*>(blocks[1].value) + 1) !=
            Status::invalid_argument ||
        pool.deallocate(blocks[0].value) != Status::ok ||
        pool.deallocate(blocks[0].value) != Status::out_of_range) {
        return false;
    }

    const auto reused = pool.allocate();
    if (!reused.ok() || reused.value != blocks[0].value) {
        return false;
    }
    if (pool.deallocate(reused.value) != Status::ok) {
        return false;
    }
    for (foundation::usize index = 1; index < 4; ++index) {
        if (pool.deallocate(blocks[index].value) != Status::ok) {
            return false;
        }
    }
    return pool.in_use() == 0 && pool.available() == pool.capacity();
}

inline bool memory_test() {
    return region_map_test() && bump_allocator_test() && fixed_pool_test();
}

}
