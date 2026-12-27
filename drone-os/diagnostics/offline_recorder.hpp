#pragma once

#include "result.hpp"
#include "status.hpp"
#include "types.hpp"
#include "../include/offline_telemetry_dictionary.hpp"
#include "protocol/offline_record.hpp"
#include "../ipc/message_channel.hpp"

namespace flightos::diagnostics {

inline constexpr foundation::u32 offline_record_tag = 0x544C4D32U;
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
