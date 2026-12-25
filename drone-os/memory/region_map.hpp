#pragma once

#include "checked_math.hpp"
#include "text_view.hpp"

namespace flightos::memory {

enum class RegionKind : foundation::u8 { ram, mmio, kernel_image, stack, heap, reserved };

struct MemoryRegion {
    foundation::u64 base;
    foundation::u64 size;
    RegionKind kind;
    foundation::TextView name;
};

constexpr bool region_valid(const MemoryRegion& region) noexcept {
    return region.size != 0 && foundation::checked_add(region.base, region.size).ok();
}

constexpr bool regions_overlap(const MemoryRegion& a, const MemoryRegion& b) noexcept {
    if (!region_valid(a) || !region_valid(b)) {
        return false;
    }
    const auto a_end = foundation::checked_add(a.base, a.size);
    const auto b_end = foundation::checked_add(b.base, b.size);
    return a.base < b_end.value && b.base < a_end.value;
}

constexpr bool region_map_valid(const MemoryRegion* regions, foundation::usize count) noexcept {
    if (count == 0) {
        return true;
    }
    if (regions == nullptr) {
        return false;
    }
    for (foundation::usize i = 0; i < count; ++i) {
        if (!region_valid(regions[i])) {
            return false;
        }
        for (foundation::usize j = 0; j < i; ++j) {
            if (regions_overlap(regions[i], regions[j])) {
                return false;
            }
        }
    }
    return true;
}

}
