#pragma once

#include "../ipc/message_channel.hpp"
#include "../services/service_registry.hpp"

namespace flightos::tests {

inline foundation::Status test_service_handler(
    void* ctx,
    foundation::u32 op,
    foundation::u64 arg) noexcept {
    foundation::u64* acc = static_cast<foundation::u64*>(ctx);
    if (acc == nullptr) {
        return foundation::Status::invalid_argument;
    }
    if (op == 1U) {
        *acc += arg;
        return foundation::Status::ok;
    }
    return foundation::Status::out_of_range;
}

struct ServiceLifetime {
    services::ServiceRegistry<1,2>* registry{};
    foundation::u32 id{};
    bool checked{};
};
inline foundation::Status self_stop(void* ctx,foundation::u32,foundation::u64) noexcept {
    auto& life=*static_cast<ServiceLifetime*>(ctx);
    using foundation::Status;
    life.checked=life.registry->invoke(life.id,0,0)==Status::invalid_argument &&
        life.registry->stop_service(life.id)==Status::ok &&
        life.registry->register_service({"other",5},self_stop,ctx).status==Status::insufficient_space;
    return life.checked?Status::ok:Status::invalid_argument;
}
inline bool service_lifetime_test() noexcept {
    using foundation::Status;
    services::ServiceRegistry<1,2> reg{};
    ServiceLifetime life{&reg};
    const auto a=reg.register_service({"first",5},self_stop,&life);
    if (!a.ok()) return false;
    life.id=a.value;
    if (reg.invoke(a.value,0,0)!=Status::ok || !life.checked || reg.active_count()!=0) return false;
    const auto b=reg.register_service({"next",4},self_stop,&life);
    if (!b.ok() || !b.value || b.value==a.value || reg.invoke(a.value,0,0)!=Status::out_of_range ||
        reg.stop_service(b.value)!=Status::ok) return false;
    return reg.register_service({"exhausted",9},self_stop,&life).status==Status::insufficient_space;
}

inline bool run_system_interfaces_tests() noexcept {
    using flightos::ipc::MessageChannel;
    using flightos::ipc::MessageHeader;
    using flightos::services::ServiceRegistry;
    using foundation::Status;
    using foundation::u8;

    MessageChannel<8, 2> chan{};
    MessageHeader hdr{};
    u8 buf[8]{};
    if (chan.receive(hdr, buf, sizeof(buf)) != Status::out_of_range) {
        return false;
    }
    if (chan.send(1, 10, nullptr, 1).status != Status::invalid_argument) {
        return false;
    }
    const u8 p1[3] = {1, 2, 3};
    const u8 p2[2] = {4, 5};
    const u8 p_big[9] = {0};
    if (chan.send(1, 10, p_big, sizeof(p_big)).status != Status::invalid_argument) {
        return false;
    }
    const auto s1 = chan.send(1, 10, p1, sizeof(p1));
    const auto s2 = chan.send(2, 20, p2, sizeof(p2));
    if (!s1.ok() || !s2.ok() || s2.value != s1.value + 1U || chan.count() != 2 ||
        chan.rejected() != 0) {
        return false;
    }
    if (chan.send(3, 30, p2, sizeof(p2)).status != Status::insufficient_space ||
        chan.rejected() != 1 || chan.dropped() != 0 ||
        chan.send(3, 30, p2, sizeof(p2)).status != Status::insufficient_space ||
        chan.rejected() != 2 || chan.dropped() != 0 ||
        chan.send(3, 30, nullptr, 1).status != Status::invalid_argument ||
        chan.rejected() != 2) {
        return false;
    }
    if (chan.receive(hdr, buf, 2) != Status::insufficient_space || chan.count() != 2) {
        return false;
    }
    if (chan.receive(hdr, buf, sizeof(buf)) != Status::ok ||
        hdr.sender != 1 || hdr.tag != 10 || hdr.length != 3 ||
        buf[0] != 1 || buf[1] != 2 || buf[2] != 3) {
        return false;
    }
    if (chan.receive(hdr, buf, sizeof(buf)) != Status::ok ||
        hdr.sender != 2 || hdr.tag != 20 || hdr.length != 2 ||
        buf[0] != 4 || buf[1] != 5) {
        return false;
    }
    // Retrying after backpressure consumes no extra sequence.
    if (!chan.send(3, 30, p2, sizeof(p2)).ok() ||
        chan.receive(hdr, buf, sizeof(buf)) != Status::ok ||
        hdr.sequence != s2.value + 1U || chan.dropped() != 0 || chan.rejected() != 2) return false;
    // An explicit permanent discard consumes exactly one sequence.
    if (chan.report_drop() != s2.value + 2U || chan.dropped() != 1 ||
        !chan.send(4, 40, p2, sizeof(p2)).ok() ||
        chan.receive(hdr, buf, sizeof(buf)) != Status::ok ||
        hdr.sequence != s2.value + 3U || chan.rejected() != 2) return false;
    chan.reset();
    if (chan.count() != 0 || chan.dropped() != 0 || chan.rejected() != 0 || chan.available() != 2) {
        return false;
    }

    ServiceRegistry<2> reg{};
    foundation::u64 acc = 0;
    if (reg.register_service({"", 0}, test_service_handler, &acc).status != Status::invalid_argument) {
        return false;
    }
    if (reg.register_service({"bad", 3}, nullptr, &acc).status != Status::invalid_argument) {
        return false;
    }
    const auto id1 = reg.register_service({"diag", 4}, test_service_handler, &acc);
    const auto id2 = reg.register_service({"mon", 3}, test_service_handler, &acc);
    if (!id1.ok() || !id2.ok() || reg.active_count() != 2) {
        return false;
    }
    if (reg.register_service({"extra", 5}, test_service_handler, &acc).status != Status::insufficient_space) {
        return false;
    }
    const auto found = reg.find_by_name({"diag", 4});
    if (!found.ok() || found.value != id1.value) {
        return false;
    }
    if (reg.invoke(id1.value, 1U, 42U) != Status::ok || acc != 42U) {
        return false;
    }
    if (reg.invoke(id1.value, 9U, 0U) != Status::out_of_range) {
        return false;
    }
    if (reg.stop_service(id1.value) != Status::ok || reg.active_count() != 1) {
        return false;
    }
    if (reg.invoke(id1.value, 1U, 1U) != Status::out_of_range) {
        return false;
    }
    if (reg.find_by_name({"diag", 4}).status != Status::out_of_range) {
        return false;
    }
    // A stopped slot is reusable, and the old id stays dead.
    const auto id3 = reg.register_service({"next", 4}, test_service_handler, &acc);
    return id3.ok() && id3.value != id1.value && reg.invoke(id1.value, 1U, 1U) == Status::out_of_range && service_lifetime_test();
}

}
