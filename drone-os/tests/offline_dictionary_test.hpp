#pragma once
#include "../diagnostics/offline_recorder.hpp"

namespace flightos::tests {
static_assert(offline::count == 0);
static_assert(!diagnostics::lookup_field(1).ok());
static_assert(!diagnostics::lookup_field(1000).ok());

// Test-only records for exercising the queue and framing independently.
constexpr foundation::Result<offline::Definition> fixture_lookup(foundation::u16 id) noexcept {
    if (id == 1) return {foundation::Status::ok, {offline::Category::diagnostics}};
    if (id == 1000) return {foundation::Status::ok, {offline::Category::software}};
    return {foundation::Status::invalid_argument, {}};
}
}
