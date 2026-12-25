#pragma once

#include "result.hpp"
#include "status.hpp"
#include "types.hpp"

namespace flightos::ipc {

struct MessageHeader {
    foundation::u32 sender = 0;
    foundation::u32 tag = 0;
    foundation::u32 sequence = 0;
    foundation::u32 length = 0;
};

template <foundation::usize MaxPayload, foundation::usize Capacity>
class MessageChannel {
    static_assert(MaxPayload > 0, "MessageChannel requires MaxPayload > 0");
    static_assert(Capacity > 0, "MessageChannel requires Capacity > 0");

    struct Slot {
        MessageHeader header{};
        foundation::u8 payload[MaxPayload]{};
    };

public:
    constexpr MessageChannel() noexcept = default;

    foundation::Result<foundation::u32> send(
        foundation::u32 sender,
        foundation::u32 tag,
        const foundation::u8* payload,
        foundation::usize length) noexcept {
        if (length > MaxPayload || (length > 0 && payload == nullptr)) {
            return {foundation::Status::invalid_argument, 0};
        }
        if (count_ == Capacity) {
            ++dropped_;
            return {foundation::Status::insufficient_space, 0};
        }
        Slot& slot = slots_[tail_];
        const foundation::u32 seq = next_seq_++;
        slot.header.sender = sender;
        slot.header.tag = tag;
        slot.header.sequence = seq;
        slot.header.length = static_cast<foundation::u32>(length);
        for (foundation::usize i = 0; i < length; ++i) {
            slot.payload[i] = payload[i];
        }
        tail_ = (tail_ + 1U) % Capacity;
        ++count_;
        return {foundation::Status::ok, seq};
    }

    foundation::Status receive(
        MessageHeader& out_header,
        foundation::u8* out_payload,
        foundation::usize out_capacity) noexcept {
        if (count_ == 0) {
            return foundation::Status::out_of_range;
        }
        const Slot& slot = slots_[head_];
        if (slot.header.length > out_capacity) {
            return foundation::Status::insufficient_space;
        }
        if (slot.header.length > 0 && out_payload == nullptr) {
            return foundation::Status::invalid_argument;
        }
        out_header = slot.header;
        for (foundation::usize i = 0; i < slot.header.length; ++i) {
            out_payload[i] = slot.payload[i];
        }
        head_ = (head_ + 1U) % Capacity;
        --count_;
        return foundation::Status::ok;
    }

    void reset() noexcept {
        head_ = 0;
        tail_ = 0;
        count_ = 0;
        dropped_ = 0;
        next_seq_ = 1;
    }

    constexpr foundation::usize count() const noexcept { return count_; }
    constexpr foundation::usize available() const noexcept { return Capacity - count_; }
    constexpr foundation::usize capacity() const noexcept { return Capacity; }
    constexpr foundation::u64 dropped() const noexcept { return dropped_; }

private:
    Slot slots_[Capacity]{};
    foundation::usize head_ = 0;
    foundation::usize tail_ = 0;
    foundation::usize count_ = 0;
    foundation::u64 dropped_ = 0;
    foundation::u32 next_seq_ = 1;
};

}
