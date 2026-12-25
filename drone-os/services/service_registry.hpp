#pragma once

#include "result.hpp"
#include "status.hpp"
#include "text_view.hpp"
#include "types.hpp"

namespace flightos::services {

using ServiceHandler = foundation::Status (*)(
    void* context,
    foundation::u32 op,
    foundation::u64 arg) noexcept;

enum class ServiceState : foundation::u8 {
    unused,
    active,
    stopped
};

struct ServiceEntry {
    ServiceHandler handler = nullptr;
    void* context = nullptr;
    foundation::u64 calls = 0;
    foundation::u32 id = 0;
    ServiceState state = ServiceState::unused;
    foundation::TextView name{nullptr, 0};
};

template <foundation::usize MaxServices = 8>
class ServiceRegistry {
    static_assert(MaxServices > 0, "ServiceRegistry requires MaxServices > 0");

public:
    constexpr ServiceRegistry() noexcept = default;

    constexpr foundation::Result<foundation::u32> register_service(
        foundation::TextView name,
        ServiceHandler handler,
        void* context) noexcept {
        if (handler == nullptr || !name.valid() || name.size == 0) {
            return {foundation::Status::invalid_argument, 0};
        }
        for (foundation::usize i = 0; i < MaxServices; ++i) {
            if (entries_[i].state == ServiceState::unused) {
                const foundation::u32 id = next_id_++;
                entries_[i].handler = handler;
                entries_[i].context = context;
                entries_[i].calls = 0;
                entries_[i].id = id;
                entries_[i].state = ServiceState::active;
                entries_[i].name = name;
                ++active_count_;
                return {foundation::Status::ok, id};
            }
        }
        return {foundation::Status::insufficient_space, 0};
    }

    foundation::Status invoke(
        foundation::u32 id,
        foundation::u32 op,
        foundation::u64 arg) noexcept {
        for (foundation::usize i = 0; i < MaxServices; ++i) {
            if (entries_[i].id == id && entries_[i].state == ServiceState::active) {
                entries_[i].calls += 1U;
                return entries_[i].handler(entries_[i].context, op, arg);
            }
        }
        return foundation::Status::out_of_range;
    }

    constexpr foundation::Status stop_service(foundation::u32 id) noexcept {
        for (foundation::usize i = 0; i < MaxServices; ++i) {
            if (entries_[i].id == id && entries_[i].state == ServiceState::active) {
                entries_[i].state = ServiceState::stopped;
                --active_count_;
                return foundation::Status::ok;
            }
        }
        return foundation::Status::out_of_range;
    }

    constexpr foundation::Result<foundation::u32> find_by_name(
        foundation::TextView name) const noexcept {
        if (!name.valid() || name.size == 0) {
            return {foundation::Status::invalid_argument, 0};
        }
        for (foundation::usize i = 0; i < MaxServices; ++i) {
            if (entries_[i].state == ServiceState::active &&
                foundation::equal(entries_[i].name, name)) {
                return {foundation::Status::ok, entries_[i].id};
            }
        }
        return {foundation::Status::out_of_range, 0};
    }

    constexpr foundation::usize active_count() const noexcept { return active_count_; }
    constexpr foundation::usize capacity() const noexcept { return MaxServices; }

private:
    ServiceEntry entries_[MaxServices]{};
    foundation::usize active_count_ = 0;
    foundation::u32 next_id_ = 1;
};

}
