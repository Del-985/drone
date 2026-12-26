#pragma once
#include "enumerator.hpp"

namespace flightos::usb::ehci {
// EHCI 1.0 capability registers, relative to the capability base.
struct Capabilities {
    u8 operational_offset{}, ports{};
    bool address64{}, per_port_power{};
};
constexpr bool capabilities(u32 cap, u32 hcs, u32 hcc, usize window, Capabilities& out) noexcept {
    out = {};
    const u8 offset = static_cast<u8>(cap);
    const u8 ports = static_cast<u8>(hcs & 0xfU);
    if ((cap >> 16) != 0x0100 || offset < 0x10 || (offset & 3U) || !ports ||
        window < static_cast<usize>(offset) + 0x44 + 4U * ports) return false;
    out = {offset, ports, (hcc & 1U) != 0, (hcs & 0x10U) != 0};
    return true;
}

// Standard EHCI operational register offsets (not absolute MMIO addresses).
inline constexpr u32 command = 0x00, status = 0x04, interrupt_enable = 0x08,
    segment = 0x10, asynchronous_list = 0x18, configure_flag = 0x40, port_status = 0x44;
inline constexpr u32 terminate = 1, qh_type = 2;
inline constexpr u32 active = 1U << 7, halted = 1U << 6, errors = 0x7cU;
inline constexpr u32 pid_out = 0, pid_in = 1, pid_setup = 2;
inline constexpr u32 ioc = 1U << 15, toggle = 1U << 31;
constexpr u32 token(u32 pid, u16 bytes, bool data1, bool interrupt) noexcept {
    return active | (3U << 10) | (pid << 8) | (static_cast<u32>(bytes) << 16) |
        (data1 ? toggle : 0) | (interrupt ? ioc : 0);
}

// Standard 32-bit EHCI DMA layout, with zero upper address words for controllers
// advertising 64-bit capability. No CPU pointer is treated as a bus address.
struct alignas(32) TransferDescriptor {
    u32 next{terminate}, alternate{terminate}, token{};
    u32 buffer[5]{}, buffer_high[5]{};
};
struct alignas(32) QueueHead {
    u32 horizontal{terminate}, characteristics{}, endpoint_capabilities{}, current{};
    u32 next{terminate}, alternate{terminate}, token{};
    u32 buffer[5]{}, buffer_high[5]{};
};
static_assert(offsetof(TransferDescriptor, buffer) == 12);
static_assert(offsetof(TransferDescriptor, buffer_high) == 32);
static_assert(offsetof(QueueHead, next) == 16);
static_assert(offsetof(QueueHead, buffer_high) == 48);
static_assert(sizeof(TransferDescriptor) == 64 && sizeof(QueueHead) == 96);
struct ControlSchedule {
    QueueHead head{};
    TransferDescriptor setup_stage{}, data_stage{}, status_stage{};
    SetupPacket setup_payload{};
    u16 expected_bytes{};
    bool inbound{}, prepared{};
};
struct DmaAddresses {
    u32 head{}, setup_stage{}, data_stage{}, status_stage{}, setup_payload{}, data_payload{};
};
constexpr bool region(u32 address, usize size, u32 alignment, bool single_page) noexcept {
    return address && size && !(address & (alignment - 1)) &&
        static_cast<u64>(address) + size <= (1ULL << 32) &&
        (!single_page || (address & 0xfffU) + size <= 4096);
}
constexpr bool overlaps(u32 a, usize an, u32 b, usize bn) noexcept {
    return static_cast<u64>(a) < static_cast<u64>(b) + bn &&
        static_cast<u64>(b) < static_cast<u64>(a) + an;
}
constexpr bool valid_dma(const DmaAddresses& a, usize bytes) noexcept {
    const u32 start[] = {a.head, a.setup_stage, a.data_stage, a.status_stage,
        a.setup_payload, a.data_payload};
    const usize size[] = {sizeof(QueueHead), sizeof(TransferDescriptor),
        sizeof(TransferDescriptor), sizeof(TransferDescriptor), 8, bytes};
    for (usize i = 0; i < 6; ++i) {
        if (!size[i]) continue;
        // First four entries are actual DMA descriptors. The payloads are
        // limited to one page to keep this initial schedule contract explicit.
        if (!region(start[i], size[i], i < 4 ? 32U : 1U, true)) return false;
        for (usize j = 0; j < i; ++j)
            if (size[j] && overlaps(start[i], size[i], start[j], size[j])) return false;
    }
    return true;
}

// Builds one asynchronous endpoint-zero ring, not a live schedule.
// Caller must map each object at its supplied DMA address, copy setup bytes and
// synchronize caches/barriers before ownership transfer. Rebuild only when idle.
constexpr bool build_control(const ControlRequest& request, const DmaAddresses& a,
                             ControlSchedule& out) noexcept {
    out = {};
    const u16 bytes = request.packet.length();
    if (!request.sequence || request.address > 127 || request.max_packet != 64 ||
        bytes > max_configuration_bytes || !valid_dma(a, bytes)) return false;
    const bool in = request.packet.inbound();
    out.setup_payload = request.packet;
    out.expected_bytes = bytes;
    out.inbound = in;
    out.head.horizontal = a.head | qh_type;
    // EPS=high speed, DTC=1, H=1, MPS=64, RL=4, endpoint=0.
    out.head.characteristics = request.address | (2U << 12) | (1U << 14) |
        (1U << 15) | (64U << 16) | (4U << 28);
    out.head.endpoint_capabilities = 1U << 30; // one transaction
    out.head.next = a.setup_stage;
    out.setup_stage.token = token(pid_setup, 8, false, false);
    out.setup_stage.buffer[0] = a.setup_payload;
    out.setup_stage.next = bytes ? a.data_stage : a.status_stage;
    if (bytes) {
        out.data_stage.next = a.status_stage;
        // A short IN packet must proceed to the status stage, not terminate.
        out.data_stage.alternate = in ? a.status_stage : terminate;
        out.data_stage.token = token(in ? pid_in : pid_out, bytes, true, false);
        out.data_stage.buffer[0] = a.data_payload;
    }
    out.status_stage.token = token(bytes && in ? pid_out : pid_in, 0, true, true);
    out.prepared = true;
    return true;
}

enum class Completion : u8 { pending, success, error };
struct TransferResult { Completion state{}; u16 bytes{}; };
// Call only on coherent, synchronized descriptor snapshots. Stage ownership
// must be reclaimed by the transport before reuse or release.
constexpr TransferResult completion(const ControlSchedule& s) noexcept {
    if (!s.prepared) return {Completion::error, 0};
    const u32 setup_token = s.setup_stage.token, data_token = s.data_stage.token,
        status_token = s.status_stage.token;
    const u32 combined = setup_token | (s.expected_bytes ? data_token : 0) | status_token;
    if (combined & errors) return {Completion::error, 0};
    if (combined & active) return {Completion::pending, 0};
    const u16 remaining = static_cast<u16>((data_token >> 16) & 0x7fffU);
    if (((setup_token | status_token) & 0x7fff0000U) ||
        (s.expected_bytes && (remaining > s.expected_bytes || (!s.inbound && remaining))))
        return {Completion::error, 0};
    return {Completion::success, static_cast<u16>(s.expected_bytes ? s.expected_bytes - remaining : 0)};
}
}
