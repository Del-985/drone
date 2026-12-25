#pragma once
#include "types.hpp"
#include "result.hpp"
namespace foundation {
template<class T, usize N> struct FixedArray {
    static_assert(N > 0);
    T values[N]{};
    constexpr usize size() const noexcept { return N; }
    constexpr Result<T> get(usize i) const noexcept {
        if (i >= N) return {Status::out_of_range, T{}};
        return {Status::ok, values[i]};
    }
    constexpr Status set(usize i, T value) noexcept {
        if (i >= N) return Status::out_of_range;
        values[i] = value;
        return Status::ok;
    }
};
}
