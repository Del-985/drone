#pragma once
#include "fixed_array.hpp"
namespace landos {
struct DiagnosticEntry {
    foundation::u32 code;
    foundation::u32 count;
};
template<foundation::usize N> class DiagnosticHistory {
    foundation::FixedArray<DiagnosticEntry,N> entries_{};
    foundation::usize used_{};
public:
    constexpr foundation::usize size() const noexcept { return used_; }
    constexpr foundation::Status append(DiagnosticEntry e) noexcept {
        if (used_ == N) return foundation::Status::insufficient_space;
        const auto s = entries_.set(used_,e);
        if (s == foundation::Status::ok) ++used_;
        return s;
    }
    constexpr foundation::Result<DiagnosticEntry> get(foundation::usize i) const noexcept {
        if (i >= used_) return {foundation::Status::out_of_range, {}};
        return entries_.get(i);
    }
};
}
