#pragma once
#include "configuration.hpp"

namespace flightos::pcie {
struct RootPort {
    Bdf bdf{};
    u8 secondary{}, subordinate{};
};
struct Inventory {
    RootPort root{};
    Function functions[8]{};
    u8 count{};
};
// Direct-attached endpoint only. Prerequisite: a trained root port with bus
// numbers already assigned by platform firmware; no bridges/switches/ARI.
inline ProbeStatus discover_direct(const ConfigReader& reader, u8 root_bus, Inventory& out) noexcept {
    out = Inventory{};
    Inventory found{};
    const Bdf root{root_bus,0,0};
    u32 id{}, cls{}, hdr{}, buses{};
    auto status = read_identity(reader,root,id);
    if (status != ProbeStatus::ok) return status;
    if ((status = read_word(reader,root,8,cls)) != ProbeStatus::ok ||
        (status = read_word(reader,root,12,hdr)) != ProbeStatus::ok ||
        (status = read_word(reader,root,0x18,buses)) != ProbeStatus::ok) return status;
    if ((cls >> 16) != 0x0604 || ((hdr >> 16) & 0x7fU) != 1) return ProbeStatus::unsupported;
    const u8 primary = static_cast<u8>(buses), secondary = static_cast<u8>(buses >> 8),
        subordinate = static_cast<u8>(buses >> 16);
    if (primary != root_bus || secondary <= primary || subordinate < secondary)
        return ProbeStatus::malformed;
    found.root = {root,secondary,subordinate};
    status = inspect_endpoint(reader,{secondary,0,0},found.functions[0]);
    if (status != ProbeStatus::ok) return status;
    found.count = 1;
    if (found.functions[0].multifunction) {
        for (u8 fn = 1; fn < 8; ++fn) {
            status = inspect_endpoint(reader,{secondary,0,fn},found.functions[found.count]);
            if (status == ProbeStatus::absent) continue;
            if (status != ProbeStatus::ok) return status;
            ++found.count;
        }
    }
    // Reject a root whose bus numbering changed during the scan.
    u32 final_buses{};
    if ((status = read_word(reader,root,0x18,final_buses)) != ProbeStatus::ok) return status;
    if (final_buses != buses) return ProbeStatus::retry;
    out = found;
    return ProbeStatus::ok;
}
}
