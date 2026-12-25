#pragma once

#include <stdint.h>

#include "result.hpp"
#include "types.hpp"

namespace flightos::memory {

template<foundation::usize BlockSize, foundation::usize BlockCount>
class FixedPool {
    static_assert(BlockSize >= sizeof(foundation::usize));
    static_assert(BlockCount > 0);

    static constexpr foundation::usize alignment = alignof(foundation::usize);
    static constexpr foundation::usize maximum =
        static_cast<foundation::usize>(-1);
    static constexpr foundation::usize stride_units =
        (BlockSize - 1) / alignment + 1;
    static_assert(stride_units <= maximum / alignment);
    static constexpr foundation::usize stride = stride_units * alignment;
    static_assert(BlockCount <= maximum / stride);
    static constexpr foundation::usize storage_size = stride * BlockCount;
    static constexpr foundation::usize bitmap_size =
        BlockCount / 8 + (BlockCount % 8 != 0);

public:
    FixedPool() noexcept : in_use_(0) {
        for (foundation::usize index = 0; index < bitmap_size; ++index) {
            occupied_[index] = 0;
        }
    }

    foundation::Result<void*> allocate() noexcept {
        for (foundation::usize index = 0; index < BlockCount; ++index) {
            if (!occupied(index)) {
                set_occupied(index, true);
                ++in_use_;
                return {foundation::Status::ok, storage_ + index * stride};
            }
        }
        return {foundation::Status::insufficient_space, nullptr};
    }

    foundation::Status deallocate(void* ptr) noexcept {
        if (ptr == nullptr) {
            return foundation::Status::invalid_argument;
        }

        const uintptr_t address = reinterpret_cast<uintptr_t>(ptr);
        const uintptr_t start = reinterpret_cast<uintptr_t>(storage_);
        if (address < start) {
            return foundation::Status::invalid_argument;
        }
        const uintptr_t offset = address - start;
        if (offset >= storage_size || offset % stride != 0) {
            return foundation::Status::invalid_argument;
        }

        const foundation::usize index =
            static_cast<foundation::usize>(offset / stride);
        if (!occupied(index)) {
            return foundation::Status::out_of_range;
        }
        set_occupied(index, false);
        --in_use_;
        return foundation::Status::ok;
    }

    constexpr foundation::usize in_use() const noexcept { return in_use_; }
    constexpr foundation::usize available() const noexcept { return BlockCount - in_use_; }
    constexpr foundation::usize capacity() const noexcept { return BlockCount; }

private:
    bool occupied(foundation::usize index) const noexcept {
        return (occupied_[index / 8] & static_cast<foundation::u8>(1u << (index % 8))) != 0;
    }

    void set_occupied(foundation::usize index, bool value) noexcept {
        const foundation::u8 mask = static_cast<foundation::u8>(1u << (index % 8));
        if (value) {
            occupied_[index / 8] |= mask;
        } else {
            occupied_[index / 8] &= static_cast<foundation::u8>(~mask);
        }
    }

    alignas(alignment) foundation::u8 storage_[storage_size];
    foundation::u8 occupied_[bitmap_size];
    foundation::usize in_use_;
};

}
