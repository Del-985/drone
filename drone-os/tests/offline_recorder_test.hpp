#pragma once

#include "../diagnostics/offline_recorder.hpp"

namespace flightos::tests {

inline bool run_offline_recorder_tests() noexcept {
    using flightos::diagnostics::OfflineRecord;
    using flightos::diagnostics::OfflineRecorder;
    using flightos::ipc::MessageHeader;
    using flightos::telemetry::Validity;
    using foundation::Status;

    if (!flightos::offline::unique() || flightos::offline::count != 100U) {
        return false;
    }
    flightos::offline::State state{};
    if (!flightos::offline::initialized(state)) {
        return false;
    }

    OfflineRecorder<2> rec{};
    MessageHeader hdr{};
    OfflineRecord out{};
    if (rec.pop(hdr, out) != Status::out_of_range) {
        return false;
    }
    if (rec.record(1U, 9999U, 100ULL, 1ULL, Validity::valid).status != Status::invalid_argument) {
        return false;
    }

    const auto s1 = rec.record(1U, 1U, 1000ULL, 42ULL, Validity::valid);
    const auto s2 = rec.record(2U, 1000U, 2000ULL, 7ULL, Validity::unavailable);
    if (!s1.ok() || !s2.ok() || s2.value != s1.value + 1U || rec.count() != 2U) {
        return false;
    }
    if (rec.record(3U, 1U, 3000ULL, 99ULL, Validity::valid).status != Status::insufficient_space ||
        rec.dropped() != 1U) {
        return false;
    }

    if (rec.pop(hdr, out) != Status::ok ||
        hdr.sender != 1U || hdr.sequence != s1.value ||
        out.field_id != 1U || out.timestamp != 1000ULL || out.value != 42ULL ||
        out.validity != Validity::valid) {
        return false;
    }
    if (rec.pop(hdr, out) != Status::ok ||
        hdr.sender != 2U || hdr.sequence != s2.value ||
        out.field_id != 1000U || out.timestamp != 2000ULL || out.value != 7ULL ||
        out.category != flightos::offline::Category::software ||
        out.validity != Validity::unavailable) {
        return false;
    }
    rec.reset();
    return rec.count() == 0U && rec.dropped() == 0U && rec.available() == 2U;
}

}
