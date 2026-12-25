#pragma once
#include "diagnostic_record.hpp"
#include "checked_math.hpp"
namespace flightos::diagnostics {
struct Summary {
    foundation::u64 information{};
    foundation::u64 warnings{};
    foundation::u64 errors{};
};
constexpr foundation::Status summarize(Summary& s, Record r) noexcept {
    using foundation::Status;
    if (!valid(r)) return Status::invalid_argument;
    auto& count = r.severity == Severity::information ? s.information :
                  r.severity == Severity::warning ? s.warnings : s.errors;
    const auto next = foundation::checked_add(count,1);
    if (next.ok()) count = next.value;
    return next.status;
}
}
