#pragma once
#include "offline_dictionary_test.hpp"

namespace flightos::tests {
inline bool run_offline_recorder_tests() noexcept {
    using namespace offline;
    using diagnostics::OfflineRecord;
    using diagnostics::OfflineRecorder;
    using ipc::MessageHeader;
    using foundation::Status;
    OfflineRecorder<2> rec{};
    MessageHeader hdr{};
    OfflineRecord out{};
    if (rec.pop(hdr, out) != Status::out_of_range) return false;
    if (rec.record(1, 9999, 100, pack(u64{1}), Validity::valid).status != Status::invalid_argument ||
        rec.record(1, 103, 100, pack(u64{1}), Validity::valid).status != Status::invalid_argument ||
        rec.count() != 0 || rec.rejected() != 0) return false;
    const auto identifier = Identifier::from({"0.8.0-dev",9});
    const auto s1 = rec.record(1, 103, 1000, pack(false), Validity::valid);
    const auto s2 = rec.record(2, 110, 2000, pack(identifier.value), Validity::valid);
    if (!identifier.ok() || !s1.ok() || !s2.ok() || s2.value != s1.value+1 || rec.count() != 2) return false;
    if (rec.record(3, 100, 3000, pack(u64{99}), Validity::valid).status != Status::insufficient_space ||
        rec.dropped() != 0 || rec.rejected() != 1) return false;
    if (rec.report_drop() != s2.value+1 || rec.dropped() != 1 || rec.rejected() != 1) return false;
    if (rec.pop(hdr, out) != Status::ok || hdr.sender != 1 || hdr.sequence != s1.value ||
        out.field_id != 103 || out.timestamp != 1000 || out.value.type != Type::boolean ||
        out.value.length != 1 || out.value.bytes[0] != 0 || out.validity != Validity::valid) return false;
    if (rec.pop(hdr, out) != Status::ok || hdr.sender != 2 || hdr.sequence != s2.value ||
        out.field_id != 110 || out.timestamp != 2000 || out.value.type != Type::identifier ||
        out.value.length != identifier.value.length || out.category != offline::Category::software) return false;
    for (usize i=0; i<out.value.length; ++i)
        if (out.value.bytes[i] != static_cast<u8>(identifier.value.bytes[i])) return false;
    if (!rec.record(3, 100, 3000, pack(u64{99}), Validity::valid).ok() ||
        rec.pop(hdr, out) != Status::ok || hdr.sequence != s2.value+2) return false;
    rec.reset();
    if (rec.record(1, 603, 1, pack(u16{10001}), Validity::valid).ok() ||
        rec.record(1, 604, 1, pack(i32{-273151}), Validity::valid).ok() ||
        rec.record(1, 500, 1, pack(static_cast<InspectionResult>(255)), Validity::valid).ok() ||
        rec.count() != 0 || rec.rejected() != 0) return false;
    if (!rec.record(1, 604, 1, pack(i32{-30000}), Validity::valid).ok() ||
        rec.pop(hdr, out) != Status::ok || read_int32(out.value) != -30000) return false;
    rec.reset();
    return rec.count() == 0 && rec.dropped() == 0 && rec.rejected() == 0 && rec.available() == 2;
}
}
