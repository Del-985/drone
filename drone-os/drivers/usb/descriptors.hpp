#pragma once
#include "types.hpp"

namespace flightos::usb {
using foundation::u8;
using foundation::u16;
using foundation::u32;
using foundation::u64;
using foundation::usize;

inline constexpr usize max_configuration_bytes = 2048;
inline constexpr usize max_interfaces = 32; // includes alternate settings
inline constexpr usize max_endpoints = 64;

constexpr u16 le16(const u8* p) noexcept {
    return static_cast<u16>(p[0] | (static_cast<u16>(p[1]) << 8));
}

struct SetupPacket {
    u8 bytes[8]{};
    constexpr u16 length() const noexcept { return le16(bytes + 6); }
    constexpr bool inbound() const noexcept { return (bytes[0] & 0x80U) != 0; }
};
constexpr SetupPacket setup(u8 type, u8 request, u16 value, u16 index, u16 length) noexcept {
    return {{type, request, static_cast<u8>(value), static_cast<u8>(value >> 8),
        static_cast<u8>(index), static_cast<u8>(index >> 8),
        static_cast<u8>(length), static_cast<u8>(length >> 8)}};
}
constexpr SetupPacket descriptor(u8 type, u8 index, u16 length) noexcept {
    return setup(0x80, 6, static_cast<u16>((static_cast<u16>(type) << 8) | index), 0, length);
}

struct Device {
    u16 usb_version{}, vendor{}, product{}, revision{};
    u8 device_class{}, subclass{}, protocol{}, configurations{};
};
constexpr bool device_prefix(const u8* p, usize n) noexcept {
    return p && n >= 8 && p[0] == 18 && p[1] == 1 &&
        le16(p + 2) >= 0x0200 && le16(p + 2) < 0x0300 && p[7] == 64;
}
constexpr bool parse_device(const u8* p, usize n, Device& out) noexcept {
    out = {};
    if (n != 18 || !device_prefix(p, n) || !p[17]) return false;
    out = {le16(p + 2), le16(p + 8), le16(p + 10), le16(p + 12),
        p[4], p[5], p[6], p[17]};
    return true;
}
struct Endpoint {
    u8 address{}, attributes{}, interval{};
    u16 max_packet{};
    u8 transactions{}; // packets per microframe for periodic endpoints
};
struct Interface {
    u8 number{}, alternate{}, interface_class{}, subclass{}, protocol{};
    u8 endpoint_count{}, first_endpoint{};
};
struct Configuration {
    u16 total_length{};
    u8 value{}, attributes{}, max_power_2ma{};
    u8 interface_count{}, endpoint_count{}; // includes alternates
    Interface interfaces[max_interfaces]{};
    Endpoint endpoints[max_endpoints]{};
};

constexpr bool configuration_header(const u8* p, usize n, u16& total) noexcept {
    total = 0;
    if (!p || n < 9 || p[0] != 9 || p[1] != 2 || !p[4] ||
        !p[5] || (p[7] & 0x9fU) != 0x80U) return false;
    const auto length = le16(p + 2);
    if (length < 9 || length > max_configuration_bytes) return false;
    total = length;
    return true;
}
constexpr bool parse_endpoint(const u8* p, Endpoint& out) noexcept {
    const u8 kind = p[3] & 3U;
    const u16 encoded = le16(p + 4);
    const u16 size = encoded & 0x7ffU;
    const u8 extra = static_cast<u8>((encoded >> 11) & 3U);
    if (!(p[2] & 0xfU) || (p[2] & 0x70U) || (encoded & 0xe000U) ||
        !size || extra == 3 || (p[3] & 0xc0U)) return false;
    // Direct high-speed device; non-default control pipes are not supported.
    if (kind == 0 || (kind == 2 && (size != 512 || extra || (p[3] & 0xfcU))) ||
        ((kind == 1 || kind == 3) && (size > 1024 || p[6] < 1 || p[6] > 16)) ||
        (kind == 3 && (p[3] & 0xfcU))) return false;
    out = {p[2], p[3], p[6], size, static_cast<u8>(extra + 1)};
    return true;
}

// On error, no partially parsed configuration is published.
constexpr bool parse_configuration(const u8* p, usize n, Configuration& out) noexcept {
    out = {};
    u16 total{};
    if (!configuration_header(p, n, total) || total != n || p[4] > max_interfaces) return false;
    Configuration candidate{};
    candidate.total_length = total;
    candidate.value = p[5];
    candidate.attributes = p[7];
    candidate.max_power_2ma = p[8];
    usize offset = 9;
    Interface* current = nullptr;
    u8 expected_endpoints = 0;
    while (offset < n) {
        if (n - offset < 2) return false;
        const auto* d = p + offset;
        const usize length = d[0];
        if (length < 2 || length > n - offset) return false;
        switch (d[1]) {
        case 1: case 2: return false;
        case 4:
            if (length < 9 || candidate.interface_count == max_interfaces ||
                d[2] >= p[4] || d[4] > max_endpoints ||
                (current && current->endpoint_count != expected_endpoints)) return false;
            for (usize i = 0; i < candidate.interface_count; ++i) {
                const auto& prior = candidate.interfaces[i];
                if (prior.number == d[2] && prior.alternate == d[3]) return false;
            }
            current = &candidate.interfaces[candidate.interface_count++];
            *current = {d[2], d[3], d[5], d[6], d[7], 0, candidate.endpoint_count};
            expected_endpoints = d[4];
            break;
        case 5: {
            if (length < 7 || !current || current->endpoint_count == expected_endpoints ||
                candidate.endpoint_count == max_endpoints) return false;
            Endpoint ep{};
            if (!parse_endpoint(d, ep)) return false;
            for (usize i = 0; i < candidate.endpoint_count; ++i) {
                if (candidate.endpoints[i].address != ep.address) continue;
                // Only alternate settings of the same interface may reuse an address.
                if (i >= current->first_endpoint) return false;
                for (usize j = 0; j + 1 < candidate.interface_count; ++j) {
                    const auto& owner = candidate.interfaces[j];
                    if (i >= owner.first_endpoint && i < owner.first_endpoint + owner.endpoint_count &&
                        owner.number != current->number) return false;
                }
            }
            candidate.endpoints[candidate.endpoint_count++] = ep;
            ++current->endpoint_count;
            break;
        }
        default: break; // class/vendor/IAD descriptors are safely skipped
        }
        offset += length;
    }
    if (!current || current->endpoint_count != expected_endpoints) return false;
    for (usize number = 0; number < p[4]; ++number) {
        bool default_found = false;
        for (usize i = 0; i < candidate.interface_count; ++i)
            if (candidate.interfaces[i].number == number && candidate.interfaces[i].alternate == 0)
                default_found = true;
        if (!default_found) return false;
    }
    out = candidate;
    return true;
}
}
