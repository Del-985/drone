#pragma once
#include "../include/diagnostic_summary.hpp"
namespace flightos::tests {
constexpr bool summary_test() {
    using namespace diagnostics;
    using foundation::Status;
    Summary s{};
    if (summarize(s,{Severity::warning,{"sample",6}})!=Status::ok) return false;
    if (summarize(s,{Severity::error,{nullptr,1}})!=Status::invalid_argument) return false;
    s.errors=UINT64_MAX;
    return summarize(s,{Severity::error,{"",0}})==Status::out_of_range &&
        s.errors==UINT64_MAX && s.warnings==1 && s.information==0;
}
static_assert(summary_test());
}
