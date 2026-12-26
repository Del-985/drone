#pragma once
#include "../include/offline_telemetry_dictionary.hpp"
namespace flightos::tests {
static_assert(offline::count==100);
static_assert(offline::unique());
static_assert(offline::initialized(offline::State{}));

static_assert(offline::dictionary[0].member == &offline::State::diagnostic_information);
static_assert(offline::dictionary[10].id == 1000);
static_assert(offline::dictionary[10].member == &offline::State::software_major);
static_assert(offline::dictionary[99].member == &offline::State::history_note_count);

constexpr bool checks_each_offline_field() noexcept {
    offline::State state{};
    for (const auto& definition : offline::dictionary) {
        auto& field = state.*definition.member;
        field.value = 1;
        if (offline::initialized(state)) return false;
        field.value = 0;
    }
    state.inspection_count.record_timestamp = 1;
    if (offline::initialized(state)) return false;
    state.inspection_count.record_timestamp = 0;
    state.fault_open_count.validity = telemetry::Validity::valid;
    return !offline::initialized(state);
}
static_assert(checks_each_offline_field());
}
