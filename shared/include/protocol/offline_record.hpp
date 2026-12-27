#pragma once
#include "protocol/offline_dictionary.hpp"

namespace flightos::diagnostics {

inline constexpr foundation::usize frame_bytes = 14U + offline::value_capacity;

struct OfflineRecord {
    foundation::u64 timestamp = 0;
    offline::Value value{};
    foundation::u16 field_id = 0;
    offline::Category category = offline::Category::diagnostics;
    telemetry::Validity validity = telemetry::Validity::unavailable;
};

constexpr foundation::Result<offline::Definition> lookup_field(foundation::u16 id) noexcept {
    return offline::describe(id);
}

constexpr void write_le16(foundation::u8* dst, foundation::u16 v) noexcept {
    dst[0] = static_cast<foundation::u8>(v & 0xFFU);
    dst[1] = static_cast<foundation::u8>((v >> 8U) & 0xFFU);
}

constexpr foundation::u16 read_le16(const foundation::u8* src) noexcept {
    return static_cast<foundation::u16>(
        static_cast<foundation::u16>(src[0]) |
        (static_cast<foundation::u16>(src[1]) << 8U));
}

constexpr void write_le64(foundation::u8* dst, foundation::u64 v) noexcept {
    for (foundation::usize i = 0; i < 8U; ++i) {
        dst[i] = static_cast<foundation::u8>((v >> (i * 8U)) & 0xFFULL);
    }
}

constexpr foundation::u64 read_le64(const foundation::u8* src) noexcept {
    foundation::u64 v = 0;
    for (foundation::usize i = 0; i < 8U; ++i) {
        v |= static_cast<foundation::u64>(src[i]) << (i * 8U);
    }
    return v;
}

constexpr void encode_record(const OfflineRecord& rec, foundation::u8 out[frame_bytes]) noexcept {
    write_le16(out, rec.field_id);
    out[2] = static_cast<foundation::u8>(rec.category);
    out[3] = static_cast<foundation::u8>(rec.validity);
    out[4] = static_cast<foundation::u8>(rec.value.type);
    out[5] = rec.value.length;
    write_le64(out + 6U, rec.timestamp);
    for (foundation::usize i=0; i<offline::value_capacity; ++i) out[14+i] = rec.value.bytes[i];
}

constexpr OfflineRecord decode_record(const foundation::u8 in[frame_bytes]) noexcept {
    OfflineRecord rec{};
    rec.field_id = read_le16(in);
    rec.category = static_cast<offline::Category>(in[2]);
    rec.validity = static_cast<telemetry::Validity>(in[3]);
    rec.value.type = static_cast<offline::Type>(in[4]);
    rec.value.length = in[5];
    rec.timestamp = read_le64(in + 6U);
    for (foundation::usize i=0; i<offline::value_capacity; ++i) rec.value.bytes[i] = in[14+i];
    return rec;
}

}
