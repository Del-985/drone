#pragma once
#include "diagnostic_summary.hpp"
#include "fixed_array.hpp"
namespace flightos::review {
enum class ReviewState : foundation::u8 { draft, reviewed, archived };
struct ReviewRecord {
    foundation::u32 identifier{};
    ReviewState state{ReviewState::draft};
    diagnostics::Summary summary{};
};
constexpr bool valid(ReviewRecord r) noexcept {
    return r.identifier != 0 &&
        (r.state == ReviewState::draft || r.state == ReviewState::reviewed ||
         r.state == ReviewState::archived);
}
template<foundation::usize N> constexpr foundation::Result<foundation::usize>
find(const foundation::FixedArray<ReviewRecord,N>& records, foundation::u32 id) noexcept {
    if (id == 0) return {foundation::Status::invalid_argument,0};
    for (foundation::usize i=0;i<N;++i) {
        const auto r=records.get(i);
        if (r.ok() && valid(r.value) && r.value.identifier==id)
            return {foundation::Status::ok,i};
    }
    return {foundation::Status::out_of_range,0};
}
}
