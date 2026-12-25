#pragma once

#include <stdint.h>

#include "checked_math.hpp"

namespace flightos::memory {

class BumpAllocator {
public:
    constexpr BumpAllocator(foundation::u8* base, foundation::usize capacity) noexcept
        : base_(base), capacity_(capacity) {}

    foundation::Result<void*> allocate(
        foundation::usize size,
        foundation::usize alignment) noexcept {
        if (base_ == nullptr || size == 0 || alignment == 0 ||
            (alignment & (alignment - 1)) != 0) {
            return {foundation::Status::invalid_argument, nullptr};
        }

        const foundation::u64 base_address =
            static_cast<foundation::u64>(reinterpret_cast<uintptr_t>(base_));
        const auto buffer_end = foundation::checked_add(
            base_address, static_cast<foundation::u64>(capacity_));
        const auto current_address = foundation::checked_add(
            base_address, static_cast<foundation::u64>(offset_));
        if (!buffer_end.ok() || !current_address.ok()) {
            return {foundation::Status::out_of_range, nullptr};
        }

        const foundation::u64 mask = static_cast<foundation::u64>(alignment - 1);
        const auto rounded_address = foundation::checked_add(current_address.value, mask);
        if (!rounded_address.ok()) {
            return {foundation::Status::out_of_range, nullptr};
        }
        const foundation::u64 aligned_address = rounded_address.value & ~mask;
        const foundation::u64 padding = aligned_address - current_address.value;
        const auto aligned_offset = foundation::checked_add(
            static_cast<foundation::u64>(offset_), padding);
        if (!aligned_offset.ok()) {
            return {foundation::Status::out_of_range, nullptr};
        }
        const auto allocation_end = foundation::checked_add(
            aligned_offset.value, static_cast<foundation::u64>(size));
        if (!allocation_end.ok()) {
            return {foundation::Status::out_of_range, nullptr};
        }
        if (allocation_end.value > static_cast<foundation::u64>(capacity_) ||
            aligned_address >= buffer_end.value) {
            return {foundation::Status::insufficient_space, nullptr};
        }

        offset_ = static_cast<foundation::usize>(allocation_end.value);
        return {
            foundation::Status::ok,
            reinterpret_cast<void*>(static_cast<uintptr_t>(aligned_address))};
    }

    constexpr void reset() noexcept { offset_ = 0; }
    constexpr foundation::usize used() const noexcept { return offset_; }
    constexpr foundation::usize remaining() const noexcept { return capacity_ - offset_; }
    constexpr foundation::usize capacity() const noexcept { return capacity_; }

private:
    foundation::u8* base_;
    foundation::usize capacity_;
    foundation::usize offset_{};
};

}
