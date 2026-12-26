#pragma once
#include "../telemetry/kernel_producers.hpp"

namespace flightos::tests::live_checks {
using namespace flightos::live;
using foundation::Status;
static_assert(elapsed_ns(10, 13, 2).value == 1500000000ULL);
static_assert(!elapsed_ns(13, 10, 2).ok());
static_assert(!elapsed_ns(10, 13, 0).ok());
static_assert(!elapsed_ns(0, UINT64_MAX, 1).ok());
static_assert(elapsed_ns(0, 1, 3).value == 333333333);

inline bool run() noexcept {
    Store store{};
    for (const auto& d : dictionary) {
        const auto sample = store.sample(d.id);
        if (!sample.ok() || sample.value.timestamp != 0 ||
            sample.value.validity != Validity::unavailable ||
            !valid_value(d, sample.value.value, sample.value.validity)) return false;
    }
    if (store.sample(static_cast<Id>(0)).ok()) return false;
    if (!publish_boot(store, {"test",4}, 55, false)) return false;
    const auto boot = store.sample(Id::self_test_passed);
    if (!boot.ok() || boot.value.validity != Validity::valid || boot.value.value.bytes[0] != 0) return false;
    if (store.publish<Id::self_test_passed>(true,54) != Status::invalid_argument) return false;
    if (store.publish<Id::battery_capacity_basis_points>(u16{10001},55) != Status::invalid_argument) return false;
    u8 bytes[64]{};
    memory::BumpAllocator arena(bytes, sizeof(bytes));
    if (!sample_heap(store,arena,60) || !arena.allocate(16,1).ok() || !sample_heap(store,arena,70)) return false;
    auto free = store.sample(Id::memory_available_bytes);
    if (!free.ok() || free.value.timestamp != 70 || free.value.value.bytes[0] != 48) return false;
    if (store.mark_missing<Id::memory_available_bytes>(Validity::invalid,80) != Status::ok) return false;
    free = store.sample(Id::memory_available_bytes);
    return free.ok() && free.value.timestamp == 80 && free.value.validity == Validity::invalid &&
        free.value.value.length == 0 && store.sample(Id::reset_reason).value.validity == Validity::unavailable;
}
}
