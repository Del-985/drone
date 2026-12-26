#pragma once
#include "../diagnostics/offline_recorder.hpp"

namespace flightos::comms {
using foundation::u8;
using foundation::u32;
using foundation::usize;
using diagnostics::OfflineRecord;

// V1: magic, version, payload length, LE32 sequence, record, LE32 CRC.
inline constexpr usize prefix = 8;
inline constexpr usize checked = prefix + diagnostics::frame_bytes;
inline constexpr usize size = checked + 4;
struct Frame { u8 bytes[size]{}; };

// CRC-32/ISO-HDLC detects accidental corruption only.
constexpr u32 checksum(const u8* data, usize length) noexcept {
    u32 crc = 0xffffffffU;
    for (usize i = 0; i < length; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xedb88320U : 0U);
    }
    return ~crc;
}

template<auto Lookup = diagnostics::lookup_field>
constexpr bool valid(const OfflineRecord& record) noexcept {
    const auto field = Lookup(record.field_id);
    return field.ok() && field.value.category == record.category &&
        (record.validity == telemetry::Validity::valid ||
         record.validity == telemetry::Validity::invalid ||
         record.validity == telemetry::Validity::unavailable);
}

template<auto Lookup = diagnostics::lookup_field>
constexpr bool encode(const OfflineRecord& record, u32 seq, Frame& out) noexcept {
    if (!valid<Lookup>(record)) return false;
    auto* b = out.bytes;
    b[0] = 'F';
    b[1] = 'O';
    b[2] = 1;
    b[3] = diagnostics::frame_bytes;
    for (usize i = 0; i < 4; ++i) b[4+i] = static_cast<u8>(seq >> (8*i));
    diagnostics::encode_record(record, b + prefix);
    const auto crc = checksum(b, checked);
    for (usize i = 0; i < 4; ++i) b[checked+i] = static_cast<u8>(crc >> (8*i));
    return true;
}

enum class Delivery { malformed, accepted, gap, duplicate, stale };

template<auto Lookup = diagnostics::lookup_field>
class Receiver {
    bool started_ = false;
    u32 last_ = 0;
public:
    constexpr Delivery receive(const u8* b, usize n, OfflineRecord& out) noexcept {
        if (!b || n != size || b[0] != 'F' || b[1] != 'O' ||
            b[2] != 1 || b[3] != diagnostics::frame_bytes) return Delivery::malformed;
        const auto crc = checksum(b, checked);
        for (usize i = 0; i < 4; ++i)
            if (b[checked+i] != static_cast<u8>(crc >> (8*i))) return Delivery::malformed;
        const auto record = diagnostics::decode_record(b + prefix);
        if (!valid<Lookup>(record)) return Delivery::malformed;
        u32 seq = 0;
        for (usize i = 0; i < 4; ++i) seq |= static_cast<u32>(b[4+i]) << (8*i);
        const auto delta = seq - last_;
        if (started_ && delta == 0) return Delivery::duplicate;
        if (started_ && delta >= (1U << 31)) return Delivery::stale;
        const bool gap = started_ && delta > 1;
        last_ = seq;
        started_ = true;
        out = record;
        return gap ? Delivery::gap : Delivery::accepted;
    }
};
}
