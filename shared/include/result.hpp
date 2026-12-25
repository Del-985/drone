#pragma once
#include "status.hpp"
namespace foundation {
template<class T> struct Result {
    Status status;
    T value;
    constexpr bool ok() const noexcept { return status == Status::ok; }
};
}
