#pragma once
#include "../drivers/pcie/discovery.hpp"
#include "../drivers/pcie/resources.hpp"
#include "../drivers/pcie/s32g3.hpp"

namespace flightos::tests::pcie_checks {
using namespace flightos::pcie;

struct Mock {
    u32 root[64]{}, ep[64]{}, extra[64]{};
    u16 fault_offset{0xffff};
    ReadStatus fault_status{ReadStatus::fault};
    usize reads{};
    bool extra_present{}, change_identity{};
    u8 identity_reads{};
    static ReadResult read(void* context,Bdf bdf,u16 offset) noexcept {
        auto& m = *static_cast<Mock*>(context);
        ++m.reads;
        if (offset >= 256 || bdf.device) return {ReadStatus::fault,0};
        if (bdf.bus == 0 && !bdf.function) return {ReadStatus::ok,m.root[offset/4]};
        if (bdf.bus != 1 || (bdf.function && (bdf.function != 3 || !m.extra_present)))
            return {ReadStatus::absent,0};
        if (offset == m.fault_offset) return {m.fault_status,0};
        if (!offset && !bdf.function && m.change_identity && ++m.identity_reads > 1)
            return {ReadStatus::ok,0x12349999};
        if (bdf.function) return {ReadStatus::ok,m.extra[offset/4]};
        return {ReadStatus::ok,m.ep[offset/4]};
    }
    ConfigReader reader() noexcept { return {this,read}; }
    void reset() noexcept {
        *this = {};
        root[0] = 0x11223344;
        root[2] = 0x06040000; root[3] = 0x00010000; root[6] = 0x00010100;
        // Synthetic identity; not an observed FN990A40.
        ep[0] = 0x56781234; ep[1] = 0x00100000; ep[2] = 0x02000101;
        ep[4] = 0x80000004; ep[5] = 1; // 64-bit BAR0, BAR1 continuation
        ep[6] = 0x90000008; // prefetchable 32-bit BAR2
        ep[0x2c/4] = 0x11112222; ep[0x34/4] = 0x40;
        ep[0x40/4] = 0x00026010; // PCIe endpoint v2, next 0x60
        ep[0x4c/4] = 0x00100013; // Gen3 x1, DLL active reporting
        ep[0x50/4] = 0x20130000; // Gen3 x1, DLL active
        ep[0x60/4] = 0x00847005; // 4 MSI vectors, 64-bit messages
        ep[0x70/4] = 0x00070011; // 8 MSI-X vectors, end
        ep[0x74/4] = 0x2002; ep[0x78/4] = 0x4002;
    }
};
inline bool discovery_tests() noexcept {
    Mock m{}; m.reset(); Inventory inventory{};
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::ok ||
        inventory.count != 1 || inventory.root.secondary != 1 ||
        inventory.functions[0].id.vendor != 0x1234 ||
        inventory.functions[0].id.subsystem_vendor != 0x2222 ||
        inventory.functions[0].bars[0].address != 0x180000000ULL ||
        inventory.functions[0].bars[1].kind != BarKind::continuation ||
        !inventory.functions[0].bars[2].prefetchable) return false;
    const auto& c = inventory.functions[0].capabilities;
    if (c.speed != 3 || c.width != 1 || !c.dll_active || c.msi_max_vectors != 4 ||
        !c.msi_64 || c.msix_vectors != 8 || c.msix_table_bar != 2 ||
        c.msix_table_offset != 0x2000 || c.msix_pba_offset != 0x4000) return false;
    m.ep[3] = 0x00800000;
    for (usize i=0;i<64;++i) m.extra[i]=m.ep[i];
    m.extra[0] = 0x56791234;
    m.extra_present = true;
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::ok ||
        inventory.count != 2 || inventory.functions[1].bdf.function != 3) return false;
    m.reset(); m.ep[0] = 0xffff0001;
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::retry || inventory.count) return false;
    m.reset(); m.ep[0] = UINT32_MAX;
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::absent || inventory.count) return false;
    m.reset(); m.ep[0x50/4] |= 1U<<27;
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::retry) return false;
    m.reset(); m.ep[0x50/4] &= ~(1U<<29);
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::link_down) return false;
    m.reset(); m.fault_offset = 0x4c; m.fault_status = ReadStatus::absent;
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::link_down) return false;
    m.reset(); m.change_identity = true;
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::retry) return false;
    m.reset(); m.root[6] = 0;
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::malformed) return false;
    m.reset(); m.ep[0x70/4] |= 0x4000; // cycle
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::malformed || inventory.count) return false;
    m.reset(); m.ep[0x40/4] = 0x00024c10; // next points into known capability body
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::malformed) return false;
    m.reset(); m.ep[0x34/4] = 0x41; // unaligned capability
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::malformed) return false;
    m.reset(); m.ep[9] = 4; // 64-bit BAR5 cannot have a high half
    if (discover_direct(m.reader(),0,inventory) != ProbeStatus::malformed) return false;
    m.reset(); m.ep[0x74/4] = 0x2001; // table points at continuation BAR
    return discover_direct(m.reader(),0,inventory) == ProbeStatus::malformed &&
        inventory.count == 0 && m.reader().read({1,32,0},0).status == ReadStatus::invalid_argument &&
        m.reader().read({1,0,0},4093).status == ReadStatus::invalid_argument;
}
inline bool resource_tests() noexcept {
    using namespace flightos::pcie::s32g3;
    ConfigAccess route{};
    if (!plan_direct_access(controller0,0,1,{0,0,0},0x18,route) ||
        route.route != Route::dbi || route.cpu_address != 0x40400018 ||
        !plan_direct_access(controller1,0,1,{1,0,3},0x34,route) ||
        route.route != Route::config_type0 || route.target != 0x01030000 ||
        route.cpu_address != 0x4fffffe034ULL ||
        plan_direct_access(controller0,0,1,{2,0,0},0,route) ||
        plan_direct_access(controller0,0,1,{1,1,0},0,route)) return false;
    u32 words[6] = {4,0,8,0,0,0};
    Bar bars[6]{};
    if (!decode_bars(words,bars)) return false;
    const auto wide = decode_memory_size(bars[0],0xffff0004,UINT32_MAX);
    const auto narrow = decode_memory_size(bars[2],0xfffff008);
    if (wide.status != SizeStatus::implemented || wide.bytes != 65536 ||
        narrow.status != SizeStatus::implemented || narrow.bytes != 4096 ||
        decode_memory_size(bars[3],0).status != SizeStatus::zero_mask ||
        decode_memory_size(bars[2],0xffffd008).status != SizeStatus::malformed ||
        decode_memory_size(bars[1],0).status != SizeStatus::unsupported) return false;
    WindowAllocator window({0x10001000,0x5800001000ULL,0x30000});
    Allocation a{};
    if (!window.allocate(BarKind::memory64,wide.bytes,a) ||
        a.pci_address != 0x10010000 || a.cpu_address != 0x5800010000ULL ||
        !window.allocate(BarKind::memory32,narrow.bytes,a) || a.pci_address != 0x10020000)
        return false;
    const auto used = window.used();
    if (window.allocate(BarKind::memory64,0x40000,a) || window.used() != used || a.bytes)
        return false;
    WindowAllocator above4g({0x100000000ULL,0x5900000000ULL,0x10000});
    if (above4g.allocate(BarKind::memory32,4096,a) || above4g.used() ||
        !above4g.allocate(BarKind::memory64,4096,a)) return false;
    WindowAllocator overflow({UINT64_MAX-10,0,16});
    return !overflow.allocate(BarKind::memory64,16,a) &&
        !window.allocate(BarKind::memory32,24,a);
}
inline bool run() noexcept { return discovery_tests() && resource_tests(); }
}
