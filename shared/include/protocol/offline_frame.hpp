#pragma once
#include "protocol/offline_record.hpp"

namespace flightos::comms {
using foundation::u8;
using foundation::u32;
using foundation::usize;
using diagnostics::OfflineRecord;

// V2: magic, version, payload length, LE32 sequence, record, LE32 CRC.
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
        offline::valid_value(field.value, record.value, record.validity);
}

template<auto Lookup = diagnostics::lookup_field>
constexpr bool encode(const OfflineRecord& record, u32 seq, Frame& out) noexcept {
    if (!valid<Lookup>(record)) return false;
    auto* b = out.bytes;
    b[0] = 'F';
    b[1] = 'O';
    b[2] = 2;
    b[3] = diagnostics::frame_bytes;
    for (usize i = 0; i < 4; ++i) b[4+i] = static_cast<u8>(seq >> (8*i));
    diagnostics::encode_record(record, b + prefix);
    const auto crc = checksum(b, checked);
    for (usize i = 0; i < 4; ++i) b[checked+i] = static_cast<u8>(crc >> (8*i));
    return true;
}

enum class Delivery {
    malformed, accepted, gap, duplicate, stale,
    unsupported_field, unsupported_field_gap
};
enum class UnknownFieldPolicy { reject, skip };

// Validate the known wire representation, not unknown field-specific semantics.
// A skipped record is never exposed to the consumer.
constexpr bool valid_unknown_field(const OfflineRecord& record) noexcept {
    const auto type = record.value.type;
    if (record.field_id == 0 ||
        record.category > offline::Category::history ||
        type < offline::Type::boolean || type > offline::Type::fault_severity)
        return false;
    const offline::Definition generic{
        static_cast<offline::Id>(record.field_id), {}, record.category,
        offline::Unit::none, type};
    return offline::valid_value(generic, record.value, record.validity);
}

template<auto Lookup = diagnostics::lookup_field>
class Receiver {
    bool anchored_ = true;
    bool received_ = false;
    u32 last_ = 0;
    UnknownFieldPolicy unknown_;
public:
    // A fresh recorder starts at sequence 1. A known different starting
    // sequence may be supplied by the session owner (including wrap to 0).
    constexpr explicit Receiver(u32 first_expected = 1,
        UnknownFieldPolicy unknown = UnknownFieldPolicy::reject) noexcept
        : last_(first_expected - 1U), unknown_(unknown) {}

    // Only for joining an existing stream whose initial sequence is unknown.
    // Loss before the first valid frame cannot be inferred in this mode.
    static constexpr Receiver late_join(
        UnknownFieldPolicy unknown = UnknownFieldPolicy::reject) noexcept {
        Receiver r{1, unknown};
        r.anchored_ = false;
        return r;
    }

    constexpr Delivery receive(const u8* b, usize n, OfflineRecord& out) noexcept {
        if (!b || n != size || b[0] != 'F' || b[1] != 'O' ||
            b[2] != 2 || b[3] != diagnostics::frame_bytes) return Delivery::malformed;
        const auto crc = checksum(b, checked);
        for (usize i = 0; i < 4; ++i)
            if (b[checked+i] != static_cast<u8>(crc >> (8*i))) return Delivery::malformed;
        const auto record = diagnostics::decode_record(b + prefix);
        const auto field = Lookup(record.field_id);
        const bool unsupported = !field.ok();
        if (unsupported) {
            if (unknown_ != UnknownFieldPolicy::skip ||
                field.status != foundation::Status::invalid_argument ||
                !valid_unknown_field(record))
                return Delivery::malformed;
        } else if (field.value.category != record.category ||
                   !offline::valid_value(field.value, record.value, record.validity)) {
            return Delivery::malformed;
        }
        u32 seq = 0;
        for (usize i = 0; i < 4; ++i) seq |= static_cast<u32>(b[4+i]) << (8*i);
        const auto delta = seq - last_;
        if (anchored_ && delta == 0) return received_ ? Delivery::duplicate : Delivery::stale;
        if (anchored_ && delta >= (1U << 31)) return Delivery::stale;
        const bool gap = anchored_ && delta > 1;
        last_ = seq;
        anchored_ = true;
        received_ = true;
        if (unsupported)
            return gap ? Delivery::unsupported_field_gap : Delivery::unsupported_field;
        out = record;
        return gap ? Delivery::gap : Delivery::accepted;
    }
};
}
