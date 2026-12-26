#pragma once
#include "offline_dictionary_test.hpp"
#include "../comms/offline_frame.hpp"

namespace flightos::tests {
inline bool offline_frame_test() noexcept {
    using namespace comms;
    constexpr u8 vector[]{'1','2','3','4','5','6','7','8','9'};
    static_assert(checksum(vector, 9) == 0xcbf43926U && size == 32);
    Frame f{};
    Receiver<fixture_lookup> rx{};
    OfflineRecord in{123, 42, 1, offline::Category::diagnostics, telemetry::Validity::valid};
    OfflineRecord out{};
    if (encode(in, 1, f) || !encode<fixture_lookup>(in, 1, f) ||
        Receiver<>{}.receive(f.bytes, size, out) != Delivery::malformed) return false;
    auto send = [&](u32 seq, Delivery expected) {
        return encode<fixture_lookup>(in, seq, f) && rx.receive(f.bytes, size, out) == expected;
    };
    if (!send(0xffffffffU, Delivery::accepted) || out.value != 42 ||
        out.timestamp != 123 || out.field_id != 1 || out.validity != in.validity ||
        out.category != in.category || !send(0, Delivery::accepted)) return false;
    in.value = 99;
    if (!send(0, Delivery::duplicate) || !send(0xffffffffU, Delivery::stale) ||
        !send(0x80000000U, Delivery::stale) || !encode<fixture_lookup>(in, 1, f)) return false;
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
    if (rx.receive(f.bytes, size, out) != Delivery::malformed || out.value != 42 ||
        !send(1, Delivery::accepted) || out.value != 99 ||
        !send(3, Delivery::gap) || !send(2, Delivery::stale)) return false;
    in.category = offline::Category::maintenance;
    if (encode<fixture_lookup>(in, 4, f)) return false;
    in.category = offline::Category::diagnostics;
    in.validity = static_cast<telemetry::Validity>(255);
    return !encode<fixture_lookup>(in, 4, f);
}
}
