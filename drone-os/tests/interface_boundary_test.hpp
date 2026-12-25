#pragma once
#include "../include/offline_review.hpp"
namespace flightos::tests {
constexpr bool interface_boundary_test() {
    using namespace diagnostics;
    using namespace review;
    using foundation::Status;
    Summary s{};
    if (summarize(s,{Severity::information,{nullptr,0}})!=Status::ok) return false;
    if (summarize(s,{static_cast<Severity>(255),{"",0}})!=Status::invalid_argument) return false;
    foundation::FixedArray<ReviewRecord,2> a{};
    if (a.set(0,{9,ReviewState::draft,{}})!=Status::ok) return false;
    if (a.set(1,{9,ReviewState::archived,{}})!=Status::ok) return false;
    return s.information==1 && s.errors==0 && s.warnings==0 &&
        !valid(ReviewRecord{9,static_cast<ReviewState>(255),{}}) &&
        find(a,9).ok() && find(a,9).value==0;
}
static_assert(interface_boundary_test());
}
