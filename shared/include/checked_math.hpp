#pragma once
#include "types.hpp"
#include "result.hpp"
namespace foundation {
constexpr Result<u64> checked_add(u64 a, u64 b) noexcept {
    if (b > UINT64_MAX - a) return {Status::out_of_range, 0};
    return {Status::ok, a+b};
}
constexpr Result<u64> checked_multiply(u64 a, u64 b) noexcept {
    if (a != 0 && b > UINT64_MAX / a) return {Status::out_of_range, 0};
    return {Status::ok, a*b};
}
}
