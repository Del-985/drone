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

// Single-producer, single-consumer ring. One context may call send() while one
// other context calls receive(). Only the producer calls report_drop().
// reset() requires producer, consumer, and observers all be quiescent.
//
// Only acquire/release loads and stores are used, no read-modify-write atomics,
// because exclusive accesses are not dependable while the MMU is off.
//
// head_ is written by the consumer and tail_ by the producer. Both run modulo
// 2 * Capacity, which distinguishes a full ring from an empty one.
//
// For the producer available() is conservative; for the consumer count() is
// conservative. Third-context observations are bounded approximate metrics,
// never admission or synchronization decisions. A full ring rejects without
// consuming a sequence; each full-ring refusal increments rejected().
// A permanently abandoned record is reported explicitly.
template <foundation::usize MaxPayload, foundation::usize Capacity>
class MessageChannel {
    static_assert(MaxPayload > 0 && MaxPayload <= UINT32_MAX, "MessageChannel payload outside wire length range");
    static_assert(__atomic_always_lock_free(sizeof(foundation::usize), nullptr));
    static_assert(__atomic_always_lock_free(sizeof(foundation::u64), nullptr));
    static_assert(Capacity > 0, "MessageChannel requires Capacity > 0");
    static_assert(Capacity <= static_cast<foundation::usize>(-1) / 4U,
                  "MessageChannel Capacity is too large");

    struct Slot {
        MessageHeader header{};
        foundation::u8 payload[MaxPayload]{};
    };

public:
    constexpr MessageChannel() noexcept = default;
    MessageChannel(const MessageChannel&) = delete;
    MessageChannel& operator=(const MessageChannel&) = delete;

    foundation::Result<foundation::u32> send(
        foundation::u32 sender,
        foundation::u32 tag,
        const foundation::u8* payload,
        foundation::usize length) noexcept {
        if (length > MaxPayload || (length > 0 && payload == nullptr)) {
            return {foundation::Status::invalid_argument, 0};
        }
        const foundation::usize tail = __atomic_load_n(&tail_, __ATOMIC_RELAXED);
        const foundation::usize head = __atomic_load_n(&head_, __ATOMIC_ACQUIRE);
        if (distance(head, tail) >= Capacity) {
            increment_saturating(rejected_);
            return {foundation::Status::insufficient_space, 0};
        }
        Slot& slot = slots_[tail % Capacity];
        const foundation::u32 seq = next_seq_++;
        slot.header.sender = sender;
        slot.header.tag = tag;
        slot.header.sequence = seq;
        slot.header.length = static_cast<foundation::u32>(length);
        for (foundation::usize i = 0; i < length; ++i) {
            slot.payload[i] = payload[i];
        }
        __atomic_store_n(&tail_, (tail + 1U) % wrap, __ATOMIC_RELEASE);
        return {foundation::Status::ok, seq};
    }

    foundation::Status receive(
        MessageHeader& out_header,
        foundation::u8* out_payload,
        foundation::usize out_capacity) noexcept {
        const foundation::usize head = __atomic_load_n(&head_, __ATOMIC_RELAXED);
        const foundation::usize tail = __atomic_load_n(&tail_, __ATOMIC_ACQUIRE);
        if (head == tail) {
            return foundation::Status::out_of_range;
        }
        const Slot& slot = slots_[head % Capacity];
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
        __atomic_store_n(&head_, (head + 1U) % wrap, __ATOMIC_RELEASE);
        return foundation::Status::ok;
    }

    // Producer only: report exactly once for a logical record that will never
    // be retried. Sequence numbering is modulo 2^32; the counter saturates.
    foundation::u32 report_drop() noexcept {
        const foundation::u32 seq = next_seq_++;
        increment_saturating(dropped_);
        return seq;
    }

    void reset() noexcept {
        head_ = 0;
        tail_ = 0;
        dropped_ = 0;
        rejected_ = 0;
        next_seq_ = 1;
    }

    foundation::usize count() const noexcept {
        const auto head = __atomic_load_n(&head_, __ATOMIC_ACQUIRE);
        const auto tail = __atomic_load_n(&tail_, __ATOMIC_ACQUIRE);
        const auto observed = distance(head, tail);
        // An unrelated observer may sample across multiple ring cycles.
        // Saturate the inconsistent snapshot, never underflow available().
        return observed <= Capacity ? observed : Capacity;
    }
    foundation::usize available() const noexcept { return Capacity - count(); }
    constexpr foundation::usize capacity() const noexcept { return Capacity; }
    foundation::u64 dropped() const noexcept {
        return __atomic_load_n(&dropped_, __ATOMIC_RELAXED);
    }

    // Counts full-ring send attempts, not distinct records. Invalid arguments
    // and receive failures do not count. Like dropped(), this saturates.
    foundation::u64 rejected() const noexcept {
        return __atomic_load_n(&rejected_, __ATOMIC_RELAXED);
    }

private:
    // Only the producer writes either counter; observers may read atomically.
    static void increment_saturating(foundation::u64& counter) noexcept {
        const auto value = __atomic_load_n(&counter, __ATOMIC_RELAXED);
        if (value != UINT64_MAX)
            __atomic_store_n(&counter, value + 1U, __ATOMIC_RELAXED);
    }

    static constexpr foundation::usize wrap = 2U * Capacity;

    static constexpr foundation::usize distance(
        foundation::usize head, foundation::usize tail) noexcept {
        return (tail + wrap - head) % wrap;
    }

    Slot slots_[Capacity]{};
    foundation::usize head_ = 0;
    foundation::usize tail_ = 0;
    foundation::u64 dropped_ = 0;
    foundation::u64 rejected_ = 0;
    foundation::u32 next_seq_ = 1;
};

}
