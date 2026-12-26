#pragma once
#include "configuration.hpp"

namespace flightos::pcie {
constexpr bool power_of_two(u64 value) noexcept { return value && !(value & (value - 1)); }

// This module only interprets externally obtained BAR sizing masks. It never
// writes all ones to a BAR or disables/enables decoding on physical hardware.
enum class SizeStatus : u8 { implemented, zero_mask, unsupported, malformed };
struct BarSize { SizeStatus status{SizeStatus::malformed}; u64 bytes{}; };
constexpr BarSize decode_memory_size(Bar bar, u32 mask_low, u32 mask_high = 0) noexcept {
    if (bar.kind == BarKind::io || bar.kind == BarKind::continuation)
        return {SizeStatus::unsupported,0};
    // Low fixed attributes must agree if the readback describes a BAR.
    if (!mask_low && !mask_high && !bar.raw_low && !bar.raw_high)
        return {SizeStatus::zero_mask,0};
    if ((mask_low & 0xfU) != (bar.raw_low & 0xfU))
        return {SizeStatus::malformed,0};
    if (bar.kind == BarKind::memory32) {
        if (mask_high) return {SizeStatus::malformed,0};
        const u32 mask = mask_low & ~0xfU;
        if (!mask) return {SizeStatus::unsupported,0}; // ambiguous full 4 GiB
        const u64 size = (1ULL << 32) - mask;
        if (!power_of_two(size)) return {SizeStatus::malformed,0};
        return {SizeStatus::implemented,size};
    }
    const u64 mask = (static_cast<u64>(mask_high) << 32) | (mask_low & ~0xfU);
    if (!mask) return {SizeStatus::unsupported,0};
    const u64 size = ~mask + 1;
    if (!power_of_two(size)) return {SizeStatus::malformed,0};
    return {SizeStatus::implemented,size};
}

struct MemoryWindow { u64 pci_base{}, cpu_base{}, bytes{}; };
struct Allocation { u64 pci_address{}, cpu_address{}, bytes{}; };
class WindowAllocator {
    MemoryWindow window_{};
    u64 used_{};
    bool valid_{};
public:
    constexpr explicit WindowAllocator(MemoryWindow window) noexcept : window_(window),
        valid_(window.bytes && window.pci_base <= UINT64_MAX - (window.bytes - 1) &&
            window.cpu_base <= UINT64_MAX - (window.bytes - 1)) {}
    constexpr u64 used() const noexcept { return used_; }
    // One monotonic arena per independently verified memory window. Actual
    // bridge/iATU windows and BAR register writes are the platform's job.
    constexpr bool allocate(BarKind kind, u64 size, Allocation& out) noexcept {
        out = {};
        if (!valid_ || !power_of_two(size) || size < 16 || used_ >= window_.bytes ||
            (kind != BarKind::memory32 && kind != BarKind::memory64)) return false;
        const auto current = window_.pci_base + used_;
        const u64 pad = (0ULL - current) & (size - 1);
        const auto remaining = window_.bytes - used_;
        if (pad > remaining || size > remaining - pad) return false;
        const u64 offset = used_ + pad;
        const u64 pci = window_.pci_base + offset;
        if (kind == BarKind::memory32 && (pci >= (1ULL << 32) || size > (1ULL << 32) - pci))
            return false;
        out = {pci,window_.cpu_base + offset,size};
        used_ = offset + size;
        return true;
    }
};
}
