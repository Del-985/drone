#pragma once
#include "descriptors.hpp"

namespace flightos::usb {
enum class Phase : u8 {
    idle, prefix, set_address, address_recovery, device, config_header, config_body,
    described, set_configuration, verify_configuration, configured, failed
};
enum class Fault : u8 { none, invalid_start, timeout, clock_regression, disconnect, transfer,
    malformed_descriptor, unexpected_configuration, sequence_exhausted };
struct ControlRequest {
    u64 sequence{};
    u8 address{};
    u8 max_packet{64};
    SetupPacket packet{};
};

// Single direct high-speed device, after physical port reset and recovery.
// Transport owns DMA, serialization, cancellation and address reservation.
class Enumerator {
    Phase phase_{Phase::idle};
    Fault fault_{Fault::none};
    bool pending_{};
    u64 sequence_{}, last_ms_{}, started_ms_{}, timeout_ms_{}, addressed_ms_{};
    u8 address_{}, config_index_{};
    u16 total_{};
    u8 prefix_[8]{}, header_[9]{};
    ControlRequest outstanding_{};
    Device device_{};
    Configuration configuration_{};

    constexpr void fail(Fault reason) noexcept {
        phase_ = Phase::failed; fault_ = reason; pending_ = false;
        device_ = {}; configuration_ = {};
    }
    constexpr bool advance_clock(u64 now) noexcept {
        if (phase_ == Phase::idle || phase_ == Phase::failed) return false;
        if (now < last_ms_) { fail(Fault::clock_regression); return false; }
        last_ms_ = now;
        if (phase_ != Phase::configured && now - started_ms_ >= timeout_ms_) {
            fail(Fault::timeout); return false;
        }
        if (phase_ == Phase::address_recovery && now - addressed_ms_ >= 2) phase_ = Phase::device;
        return true;
    }
public:
    constexpr Phase phase() const noexcept { return phase_; }
    constexpr Fault fault() const noexcept { return fault_; }
    constexpr const Device& device() const noexcept { return device_; }
    constexpr const Configuration& configuration() const noexcept { return configuration_; }
    // Caller must quiesce any previous transfer and perform a fresh port reset first.
    constexpr bool begin(u8 address, u64 now_ms, u64 timeout_ms = 5000, u8 config_index = 0) noexcept {
        if (phase_ != Phase::idle && phase_ != Phase::failed) return false;
        if (!address || address > 127 || timeout_ms <= 2) {
            fail(Fault::invalid_start); return false;
        }
        started_ms_ = last_ms_ = now_ms; timeout_ms_ = timeout_ms; address_ = address;
        config_index_ = config_index; total_ = 0; pending_ = false; fault_ = Fault::none;
        device_ = {}; configuration_ = {}; phase_ = Phase::prefix;
        return true;
    }
    constexpr void disconnect() noexcept { fail(Fault::disconnect); }
    constexpr bool poll(u64 now_ms) noexcept { return advance_clock(now_ms); }
    constexpr bool configure(u64 now_ms) noexcept {
        if (!advance_clock(now_ms) || phase_ != Phase::described) return false;
        phase_ = Phase::set_configuration;
        return true;
    }
    constexpr bool take_request(u64 now_ms, ControlRequest& out) noexcept {
        if (!advance_clock(now_ms) || pending_) return false;
        SetupPacket p{};
        u8 target = address_;
        switch (phase_) {
        case Phase::prefix: p = descriptor(1, 0, 8); target = 0; break;
        case Phase::set_address: p = setup(0, 5, address_, 0, 0); target = 0; break;
        case Phase::device: p = descriptor(1, 0, 18); break;
        case Phase::config_header: p = descriptor(2, config_index_, 9); break;
        case Phase::config_body: p = descriptor(2, config_index_, total_); break;
        case Phase::set_configuration: p = setup(0, 9, configuration_.value, 0, 0); break;
        case Phase::verify_configuration: p = setup(0x80, 8, 0, 0, 1); break;
        default: return false;
        }
        if (sequence_ == UINT64_MAX) { fail(Fault::sequence_exhausted); return false; }
        outstanding_ = {++sequence_, target, 64, p};
        pending_ = true; out = outstanding_;
        return true;
    }
    // A stale completion never consumes the current request.
    constexpr bool complete(u64 sequence, bool success, const u8* data, usize length, u64 now_ms) noexcept {
        if (!advance_clock(now_ms) || !pending_ || sequence != outstanding_.sequence) return false;
        pending_ = false;
        if (!success || length != outstanding_.packet.length() || (length && !data)) {
            fail(Fault::transfer); return false;
        }
        bool valid = true;
        switch (phase_) {
        case Phase::prefix:
            valid = device_prefix(data, length);
            if (valid) for (usize i = 0; i < 8; ++i) prefix_[i] = data[i];
            phase_ = Phase::set_address;
            break;
        case Phase::set_address: addressed_ms_ = now_ms; phase_ = Phase::address_recovery; break;
        case Phase::device:
            valid = parse_device(data, length, device_) && config_index_ < device_.configurations;
            if (valid) for (usize i = 0; i < 8; ++i) if (data[i] != prefix_[i]) valid = false;
            phase_ = Phase::config_header;
            break;
        case Phase::config_header:
            valid = configuration_header(data, length, total_);
            if (valid) for (usize i = 0; i < 9; ++i) header_[i] = data[i];
            phase_ = Phase::config_body;
            break;
        case Phase::config_body:
            valid = parse_configuration(data, length, configuration_);
            if (valid) for (usize i = 0; i < 9; ++i) if (data[i] != header_[i]) valid = false;
            phase_ = Phase::described;
            break;
        case Phase::set_configuration: phase_ = Phase::verify_configuration; break;
        case Phase::verify_configuration:
            if (data[0] != configuration_.value) { fail(Fault::unexpected_configuration); return false; }
            phase_ = Phase::configured;
            break;
        default: valid = false; break;
        }
        if (!valid) fail(Fault::malformed_descriptor);
        return valid;
    }
};
}
