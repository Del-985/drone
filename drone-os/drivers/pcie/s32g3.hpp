#pragma once
#include "configuration.hpp"

namespace flightos::pcie::s32g3 {
// Resource descriptions from public NXP S32G PCIe device-tree proposal and
// bindings. Not CPU mappings. Confirm against the exact BSP and board revision.
struct Region { u64 base{}, length{}; };
struct Resources { Region dbi{}, dbi2{}, atu{}, dma{}, control{}, config{}; };
inline constexpr Resources controller0{
    {0x40400000,0x1000},{0x40420000,0x1000},{0x40460000,0x1000},
    {0x40470000,0x1000},{0x40481000,0xf8},{0x5fffffe000ULL,0x2000}
};
inline constexpr Resources controller1{
    {0x44100000,0x1000},{0x44120000,0x1000},{0x44160000,0x1000},
    {0x44170000,0x1000},{0x44181000,0xf8},{0x4fffffe000ULL,0x2000}
};
// An 8 KiB aperture is NOT a flat 256-bus ECAM mapping. The platform must
// serialize DBI access or outbound iATU configuration and aperture access.
enum class Route : u8 { dbi, config_type0 };
struct ConfigAccess {
    Route route{};
    u64 cpu_address{};
    u32 target{}; // configuration TLP bus/device/function encoding for iATU
};
constexpr bool plan_direct_access(const Resources& resources, u8 root_bus, u8 secondary,
                                  Bdf bdf, u16 offset, ConfigAccess& out) noexcept {
    out = {};
    if (!bdf.valid() || secondary <= root_bus || offset > 4092 || (offset & 3U)) return false;
    if (bdf.bus == root_bus) {
        if (bdf.device || bdf.function || resources.dbi.length < 4096 ||
            !resources.dbi.base || resources.dbi.base > UINT64_MAX - offset) return false;
        out = {Route::dbi,resources.dbi.base + offset,0};
        return true;
    }
    if (bdf.bus != secondary || bdf.device || resources.config.length < 4096 ||
        !resources.config.base || resources.config.base > UINT64_MAX - offset) return false;
    const u32 target = (static_cast<u32>(bdf.bus) << 24) |
        (static_cast<u32>(bdf.device) << 19) | (static_cast<u32>(bdf.function) << 16);
    out = {Route::config_type0,resources.config.base + offset,target};
    return true;
}
}
