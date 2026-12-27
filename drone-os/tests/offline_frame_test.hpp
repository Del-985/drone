#pragma once
#include "offline_dictionary_test.hpp"
#include "../comms/offline_frame.hpp"

namespace flightos::tests {
inline bool offline_frame_test() noexcept {
    using namespace comms;
    constexpr u8 vector[]{'1','2','3','4','5','6','7','8','9'};
    static_assert(checksum(vector, 9) == 0xcbf43926U && size == 58);
    Frame f{};
    Receiver<> rx{0xffffffffU};
    OfflineRecord in{123, offline::pack(foundation::u64{42}), 100, offline::Category::diagnostics, telemetry::Validity::valid};
    OfflineRecord out{};
    auto send = [&](u32 seq, Delivery expected) {
        return encode(in, seq, f) && rx.receive(f.bytes, size, out) == expected;
    };
    if (!send(0xffffffffU, Delivery::accepted) || out.value.bytes[0] != 42 ||
        out.timestamp != 123 || out.field_id != 100 || out.validity != in.validity ||
        out.category != in.category || !send(0, Delivery::accepted)) return false;
    in.value = offline::pack(foundation::u64{99});
    if (!send(0, Delivery::duplicate) || !send(0xffffffffU, Delivery::stale) ||
        !send(0x80000000U, Delivery::stale) || !encode(in, 1, f)) return false;
    if (rx.receive(nullptr, size, out) != Delivery::malformed ||
        rx.receive(f.bytes, size+1, out) != Delivery::malformed) return false;
    for (usize n = 0; n < size; ++n) {
        if (rx.receive(f.bytes, n, out) != Delivery::malformed) return false;
        for (unsigned bit = 0; bit < 8; ++bit) {
            f.bytes[n] ^= 1U << bit;
            if (rx.receive(f.bytes, size, out) != Delivery::malformed) return false;
            f.bytes[n] ^= 1U << bit;
        }
    }
    // Recompute a valid CRC over an unknown dictionary ID.
    f.bytes[prefix] = 0;
    const auto crc = checksum(f.bytes, checked);
    for (usize i = 0; i < 4; ++i) f.bytes[checked+i] = static_cast<u8>(crc >> (8*i));
    if (rx.receive(f.bytes, size, out) != Delivery::malformed || out.value.bytes[0] != 42 ||
        !send(1, Delivery::accepted) || out.value.bytes[0] != 99 ||
        !send(3, Delivery::gap) || !send(2, Delivery::stale)) return false;
    in.category = offline::Category::maintenance;
    if (encode(in, 4, f)) return false;
    in.category = offline::Category::diagnostics;
    in.validity = static_cast<telemetry::Validity>(255);
    if (encode(in, 4, f)) return false;
    in.validity = telemetry::Validity::valid;
    in.value = offline::pack(true);
    if (encode(in, 4, f)) return false;
    in.field_id = 103;
    if (!encode(in, 4, f) || rx.receive(f.bytes, size, out) != Delivery::accepted ||
        out.value.type != offline::Type::boolean || out.value.bytes[0] != 1) return false;
    // Fresh sessions know the first sequence, even if earlier frames vanished.
    Receiver<> fresh{};
    if (!encode(in, 0, f) || fresh.receive(f.bytes, size, out) != Delivery::stale ||
        !encode(in, 3, f) || fresh.receive(f.bytes, size-1, out) != Delivery::malformed ||
        fresh.receive(f.bytes, size, out) != Delivery::gap ||
        fresh.receive(f.bytes, size, out) != Delivery::duplicate ||
        !encode(in, 4, f) || fresh.receive(f.bytes, size, out) != Delivery::accepted) return false;
    Receiver<> normal{};
    if (!encode(in, 1, f) || normal.receive(f.bytes, size, out) != Delivery::accepted) return false;
    Receiver<> wrapped{0};
    if (!encode(in, 0, f) || wrapped.receive(f.bytes, size, out) != Delivery::accepted) return false;
    auto late = Receiver<>::late_join();
    if (!encode(in, 12345, f) || late.receive(f.bytes, size, out) != Delivery::accepted ||
        !encode(in, 12347, f) || late.receive(f.bytes, size, out) != Delivery::gap) return false;
    // Exercise all remaining supported types, including missing values.
    const auto text = offline::Identifier::from({"board-A",7});
    const OfflineRecord cases[] = {
        {123, offline::pack(foundation::u16{65535}), 111, offline::Category::software, telemetry::Validity::valid},
        {123, offline::pack(foundation::u32{0x12345678}), 102, offline::Category::diagnostics, telemetry::Validity::valid},
        {123, offline::pack(offline::ResetReason::watchdog), 104, offline::Category::diagnostics, telemetry::Validity::valid},
        {123, offline::pack(text.value), 120, offline::Category::inventory, telemetry::Validity::valid},
        {123, offline::missing(offline::Type::boolean), 130, offline::Category::maintenance, telemetry::Validity::unavailable},
        {123, offline::pack(offline::i32{-30000}), 604, offline::Category::energy_records, telemetry::Validity::valid},
        {123, offline::pack(offline::u16{10000}), 603, offline::Category::energy_records, telemetry::Validity::valid},
        {123, offline::pack(offline::InspectionResult::failed), 700, offline::Category::airframe_records, telemetry::Validity::valid},
        {123, offline::pack(offline::UpdateResult::rolled_back), 303, offline::Category::software, telemetry::Validity::valid},
        {123, offline::pack(offline::FaultSeverity::warning), 901, offline::Category::fault_records, telemetry::Validity::valid}
    };
    u32 seq = 5;
    for (const auto& sample : cases) {
        if (!encode(sample, seq++, f) || rx.receive(f.bytes, size, out) != Delivery::accepted ||
            out.timestamp != sample.timestamp || out.field_id != sample.field_id ||
            out.validity != sample.validity || out.value.type != sample.value.type ||
            out.value.length != sample.value.length) return false;
        for (usize i=0; i<offline::value_capacity; ++i)
            if (out.value.bytes[i] != sample.value.bytes[i]) return false;
    }
    // A structurally valid CRC cannot legitimize an invalid boolean.
    if (!encode(in, seq, f)) return false;
    f.bytes[prefix+14] = 2;
    const auto bad_crc = checksum(f.bytes, checked);
    for (usize i=0; i<4; ++i) f.bytes[checked+i] = static_cast<u8>(bad_crc >> (8*i));
    if (rx.receive(f.bytes, size, out) != Delivery::malformed) return false;
    // Version-1 frames are rejected even if presented at the new size.
    f.bytes[2] = 1;
    return rx.receive(f.bytes, size, out) == Delivery::malformed;
}
}
