#pragma once
#include "../drivers/usb/ehci.hpp"
#include "../drivers/usb/s32g3.hpp"

namespace flightos::tests::usb_checks {
using namespace flightos::usb;

inline constexpr u8 mock_device[] = {
    18,1,0,2,0,0,0,64,0x34,0x12,0x78,0x56,0,1,0,0,0,1
};
// Synthetic composite device, NOT an observed FN990A40 descriptor.
inline constexpr u8 mock_config[] = {
    9,2,66,0,2,3,0,0x80,50,
    9,4,0,0,1,0xff,0,0,0,
    4,0x24,1,2,
    7,5,0x81,2,0,2,0,
    9,4,0,1,1,0xff,0,0,0,
    7,5,0x81,2,0,2,0,
    9,4,1,0,1,0xff,0,0,0,
    7,5,0x02,2,0,2,0,
    5,0x24,0,0,0
};
static_assert(sizeof(mock_config) == 66);

inline bool descriptor_tests() noexcept {
    Device d{};
    Configuration c{};
    if (!parse_device(mock_device, sizeof(mock_device), d) || d.vendor != 0x1234 ||
        d.product != 0x5678 || !parse_configuration(mock_config, sizeof(mock_config), c) ||
        c.value != 3 || c.interface_count != 3 || c.endpoint_count != 3 ||
        c.interfaces[1].alternate != 1 || c.endpoints[1].address != 0x81 ||
        c.endpoints[2].max_packet != 512) return false;
    u8 invalid[sizeof(mock_config)]{};
    for (usize i = 0; i < sizeof(invalid); ++i) invalid[i] = mock_config[i];
    auto reject = [&](usize offset, u8 value) noexcept {
        const u8 old = invalid[offset];
        invalid[offset] = value;
        const bool result = !parse_configuration(invalid, sizeof(invalid), c) &&
            c.interface_count == 0 && c.endpoint_count == 0;
        invalid[offset] = old;
        return result;
    };
    if (!reject(9,0) || !reject(9,255) || !reject(13,2) || !reject(24,0) ||
        !reject(26,1) || !reject(32,0) || !reject(48,2) || !reject(56,0x81) ||
        !reject(8 - 1,0) || !reject(2,65) || !reject(4,3)) return false;
    for (usize n=0; n<sizeof(mock_config); ++n)
        if (parse_configuration(mock_config, n, c)) return false;
    return !parse_device(mock_device, 17, d) &&
        !parse_device(nullptr, 18, d) && !parse_configuration(nullptr, 66, c);
}

inline bool enumeration_tests() noexcept {
    Enumerator e{};
    ControlRequest r{}, spare{};
    if (!e.begin(7, 10, 100) || !e.take_request(10, r) || r.address ||
        r.packet.bytes[1] != 6 || r.packet.length() != 8 || e.take_request(10, spare) ||
        e.complete(r.sequence + 1, true, mock_device, 8, 10) ||
        !e.complete(r.sequence, true, mock_device, 8, 11) ||
        !e.take_request(11, r) || r.packet.bytes[1] != 5 || r.packet.bytes[2] != 7 ||
        r.address || !e.complete(r.sequence, true, nullptr, 0, 12) ||
        e.take_request(13, r) || !e.take_request(14, r) ||
        r.address != 7 || r.packet.length() != 18 ||
        !e.complete(r.sequence, true, mock_device, 18, 14) ||
        !e.take_request(14, r) || r.packet.length() != 9 ||
        !e.complete(r.sequence, true, mock_config, 9, 15) ||
        !e.take_request(15, r) || r.packet.length() != sizeof(mock_config) ||
        !e.complete(r.sequence, true, mock_config, sizeof(mock_config), 16) ||
        e.phase() != Phase::described || e.take_request(16, r) ||
        !e.configure(16) || !e.take_request(16, r) ||
        r.packet.bytes[1] != 9 || r.packet.bytes[2] != 3 ||
        !e.complete(r.sequence, true, nullptr, 0, 17) ||
        !e.take_request(17, r) || r.packet.bytes[1] != 8) return false;
    const u8 configured = 3;
    if (!e.complete(r.sequence, true, &configured, 1, 18) ||
        e.phase() != Phase::configured || !e.poll(1000) ||
        e.begin(9, 1000)) return false;
    const auto prior = r.sequence;
    e.disconnect();
    if (e.phase() != Phase::failed || e.fault() != Fault::disconnect ||
        e.configuration().interface_count || !e.begin(8, 1001, 10) ||
        !e.take_request(1001, r) || e.complete(prior, true, mock_device, 8, 1002) ||
        e.poll(1011) || e.fault() != Fault::timeout) return false;
    if (!e.begin(1, 1020) || e.poll(1019) || e.fault() != Fault::clock_regression ||
        !e.begin(1, 1030) || !e.take_request(1030, r) ||
        e.complete(r.sequence, false, mock_device, 8, 1031) ||
        e.fault() != Fault::transfer ||
        !e.begin(1, 1040) || !e.take_request(1040, r) ||
        e.complete(r.sequence, true, mock_device, 7, 1041) ||
        e.fault() != Fault::transfer || e.begin(128, 1050)) return false;
    if (!e.begin(1, 1060) || !e.take_request(1060, r)) return false;
    const u8 wrong_prefix[8] = {18,1,0,2,0,0,0,8};
    return !e.complete(r.sequence, true, wrong_prefix, 8, 1061) &&
        e.fault() == Fault::malformed_descriptor;
}

inline bool verification_tests() noexcept {
    Enumerator e{};
    ControlRequest r{};
    auto stage = [&](const u8* data, usize length, u64 time) noexcept {
        return e.take_request(time, r) && e.complete(r.sequence, true, data, length, time);
    };
    if (!e.begin(2,0) || !stage(mock_device,8,0) || !stage(nullptr,0,1) ||
        !stage(mock_device,18,3) || !stage(mock_config,9,3) ||
        !stage(mock_config,sizeof(mock_config),3) || !e.configure(4) ||
        !stage(nullptr,0,4) || !e.take_request(4,r)) return false;
    const u8 wrong = 0;
    if (e.complete(r.sequence,true,&wrong,1,4) ||
        e.fault() != Fault::unexpected_configuration || e.configuration().value) return false;
    if (!e.begin(2,5) || !stage(mock_device,8,5) || !stage(nullptr,0,6) ||
        !stage(mock_device,18,8) || !stage(mock_config,9,8)) return false;
    u8 changed[sizeof(mock_config)]{};
    for (usize i=0; i<sizeof(changed); ++i) changed[i] = mock_config[i];
    changed[5] = 4;
    return !stage(changed,sizeof(changed),9) && e.fault() == Fault::malformed_descriptor;
}

inline bool ehci_tests() noexcept {
    using namespace ehci;
    Capabilities cap{};
    if (!capabilities(0x01000020, 0x11, 1, 0x100, cap) ||
        cap.operational_offset != 32 || cap.ports != 1 || !cap.address64 || !cap.per_port_power ||
        capabilities(0x01000020, 0x11, 1, 0x60, cap) ||
        capabilities(0x01000021, 0x11, 1, 0x100, cap)) return false;
    ControlSchedule s{};
    if (completion(s).state != Completion::error) return false;
    const DmaAddresses a{0x1000,0x1080,0x10c0,0x1100,0x1140,0x2000};
    const ControlRequest r{1,7,64,descriptor(2,0,66)};
    if (!build_control(r,a,s) || s.head.horizontal != (a.head | 2) ||
        s.head.next != a.setup_stage || s.setup_stage.next != a.data_stage ||
        s.data_stage.next != a.status_stage || s.data_stage.alternate != a.status_stage ||
        s.status_stage.next != terminate ||
        s.setup_stage.token != 0x00080e80U || s.data_stage.token != 0x80420d80U ||
        s.status_stage.token != 0x80008c80U || completion(s).state != Completion::pending)
        return false;
    s.setup_stage.token &= ~(active | 0x7fff0000U);
    s.data_stage.token = (s.data_stage.token & ~(active | 0x7fff0000U)) | (3U << 16);
    s.status_stage.token &= ~active;
    const auto done = completion(s);
    if (done.state != Completion::success || done.bytes != 63) return false;
    s.data_stage.token |= halted;
    if (completion(s).state != Completion::error) return false;
    if (!build_control({2,0,64,setup(0,5,7,0,0)},a,s) ||
        s.setup_stage.next != a.status_stage || s.status_stage.token != 0x80008d80U)
        return false;
    auto bad = a;
    bad.data_payload = a.head;
    if (build_control(r,bad,s)) return false;
    bad = a; bad.head = 0x1fe0;
    if (build_control(r,bad,s)) return false;
    bad = a; bad.data_payload = 0x2ff0;
    if (build_control(r,bad,s)) return false;
    bad = a; bad.setup_stage += 1;
    return !build_control(r,bad,s);
}
inline bool run() noexcept { return descriptor_tests() && enumeration_tests() && verification_tests() && ehci_tests(); }
}
