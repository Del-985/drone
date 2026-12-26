#pragma once
#include "live_store.hpp"
#include "checked_math.hpp"
#include "../memory/bump_allocator.hpp"

namespace flightos::live {

// Counter timestamp relative to kernel entry. Architectural CNTFRQ is 32 bits.
constexpr foundation::Result<u64> elapsed_ns(u64 start, u64 now, u64 frequency) noexcept {
    if (now < start || frequency == 0 || frequency > UINT32_MAX)
        return {foundation::Status::invalid_argument, 0};
    constexpr u64 ns_per_second = 1000000000ULL;
    const auto ticks = now - start;
    const auto seconds = foundation::checked_multiply(ticks / frequency, ns_per_second);
    if (!seconds.ok()) return seconds;
    const u64 fractional = ((ticks % frequency) * ns_per_second) / frequency;
    return foundation::checked_add(seconds.value, fractional);
}

// Managed heap capacity, excluding stack, image, and unmanaged RAM.
inline bool sample_heap(Store& store, const memory::BumpAllocator& arena, u64 timestamp) noexcept {
    return store.publish<Id::memory_total_bytes>(static_cast<u64>(arena.capacity()), timestamp) == foundation::Status::ok &&
        store.publish<Id::memory_available_bytes>(static_cast<u64>(arena.remaining()), timestamp) == foundation::Status::ok;
}

inline bool publish_boot(Store& store, foundation::TextView version, u64 timestamp,
                         bool self_tests_passed) noexcept {
    const auto firmware = Identifier::from(version);
    if (!firmware.ok()) return false;
    return store.publish<Id::firmware_version>(firmware.value, timestamp) == foundation::Status::ok &&
        store.publish<Id::schema_revision>(schema_version, timestamp) == foundation::Status::ok &&
        store.publish<Id::boot_duration_ns>(timestamp, timestamp) == foundation::Status::ok &&
        store.publish<Id::self_test_passed>(self_tests_passed, timestamp) == foundation::Status::ok;
}
}
