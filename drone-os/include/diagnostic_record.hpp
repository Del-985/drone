#pragma once
#include "types.hpp"
#include "text_view.hpp"
namespace flightos::diagnostics {
enum class Severity : foundation::u8 { information, warning, error };
struct Record {
    Severity severity;
    foundation::TextView message;
};
constexpr bool valid(Record r) noexcept {
    return r.message.valid() &&
        (r.severity == Severity::information ||
         r.severity == Severity::warning ||
         r.severity == Severity::error);
}
}
