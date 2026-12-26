#pragma once

#include "result.hpp"
#include "status.hpp"
#include "types.hpp"
#include "../include/offline_telemetry_dictionary.hpp"
#include "../ipc/message_channel.hpp"

namespace flightos::diagnostics {

inline constexpr foundation::u32 offline_record_tag = 0x544C4D32U;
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

// Offline administrative/diagnostic/maintenance record buffer only; not live flight telemetry.
template <foundation::usize Capacity = 8, auto Lookup = lookup_field>
class OfflineRecorder {
    static_assert(Capacity > 0, "OfflineRecorder requires Capacity > 0");

public:
    constexpr OfflineRecorder() noexcept = default;

    foundation::Result<foundation::u32> record(
        foundation::u32 sender,
        foundation::u16 field_id,
        foundation::u64 timestamp,
        const offline::Value& value,
        telemetry::Validity validity) noexcept {
        const auto def = Lookup(field_id);
        if (!def.ok() || !offline::valid_value(def.value, value, validity)) {
            return {foundation::Status::invalid_argument, 0};
        }
        OfflineRecord rec{};
        rec.timestamp = timestamp;
        rec.value = value;
        rec.field_id = field_id;
        rec.category = def.value.category;
        rec.validity = validity;
        foundation::u8 frame[frame_bytes]{};
        encode_record(rec, frame);
        return channel_.send(sender, offline_record_tag, frame, frame_bytes);
    }

    foundation::Status pop(ipc::MessageHeader& out_header, OfflineRecord& out_record) noexcept {
        foundation::u8 frame[frame_bytes]{};
        const auto st = channel_.receive(out_header, frame, frame_bytes);
        if (st != foundation::Status::ok) {
            return st;
        }
        if (out_header.tag != offline_record_tag || out_header.length != frame_bytes) {
            return foundation::Status::invalid_argument;
        }
        out_record = decode_record(frame);
        return foundation::Status::ok;
    }

    // Call only when a validated logical record is permanently discarded.
    foundation::u32 report_drop() noexcept { return channel_.report_drop(); }
    void reset() noexcept { channel_.reset(); }

    foundation::usize count() const noexcept { return channel_.count(); }
    foundation::usize available() const noexcept { return channel_.available(); }
    constexpr foundation::usize capacity() const noexcept { return channel_.capacity(); }
    foundation::u64 dropped() const noexcept { return channel_.dropped(); }
    foundation::u64 rejected() const noexcept { return channel_.rejected(); }

private:
    ipc::MessageChannel<frame_bytes, Capacity> channel_{};
};

}
