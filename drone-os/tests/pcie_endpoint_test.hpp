#pragma once
#include "pcie_root_port_test.hpp"
#include "../drivers/pcie/endpoint.hpp"
#include "../drivers/pcie/msi_receiver.hpp"
#include "../memory/dma_pool.hpp"

namespace flightos::tests::pcie_endpoint_checks {
using namespace flightos::pcie;
using namespace flightos::pcie::s32g3;
using pcie_root_checks::SimulatedPort;

inline void prepare_fixture(SimulatedPort& s) noexcept {
    s.reset(); s.provision=true;
    s.binding.memory={{0x10000000,0x5800000000ULL,0x100000},0x180000000ULL,1};
    s.config.root[1]=0x00100000; // status bits must never be echoed
}
inline bool irq_verify(void* p,Bdf bdf,InterruptMode mode,const InterruptRoute* routes,u8 count) noexcept {
    auto& s=*static_cast<SimulatedPort*>(p);
    if (!s.held || bdf.bus!=1 || !count || mode==InterruptMode::none || !routes || s.config.ep[1]&4)
        return false;
    s.irq_verified=true; return true;
}
inline bool irq_revoke(void* p,Bdf) noexcept {
    auto& s=*static_cast<SimulatedPort*>(p);
    s.irq_revoked=true; return s.held && !s.deny_revoke;
}
inline bool dma_verify(void* p,Bdf bdf) noexcept {
    auto& s=*static_cast<SimulatedPort*>(p);
    if (!s.held || bdf.bus!=1 || s.deny_dma || !s.irq_verified || s.config.ep[1]&4) return false;
    s.dma_verified=true; return true;
}
inline bool dma_revoke(void* p,Bdf) noexcept {
    auto& s=*static_cast<SimulatedPort*>(p);
    s.dma_revoked=true; s.dma_enabled_at_revoke=(s.config.ep[1]&4)!=0;
    return s.held && !s.deny_revoke;
}
inline bool success(bool msix) noexcept {
    SimulatedPort s{}; prepare_fixture(s);
    RootPortSession port(s.io(),s.binding);
    if (!pcie_root_checks::make_ready(s,port)) return false;
    Inventory inv{};
    if (discover_direct(port.reader(),0,inv)!=ProbeStatus::ok) return false;
    EndpointSession ep(port.bus(),inv.root.bdf,inv.functions[0]);
    if (!ep.prepare(s.binding.memory.window) || ep.phase()!=EndpointPhase::memory_ready ||
        ep.layout().bars[0].allocation.bytes!=0x10000 || ep.layout().bars[0].allocation.pci_address!=0x10000000 ||
        ep.layout().bars[2].allocation.pci_address!=0x10010000 ||
        s.config.ep[4]!=0x10000004 || s.config.ep[5]!=0 || s.config.ep[6]!=0x10010008 ||
        !s.memory_ready() || (s.config.ep[1]&4U) || (s.config.root[1]&4U) ||
        s.config.root[0x20/4]!=0x10001000 || !s.clean()) return false;
    const InterruptBinding irq{&s,irq_verify,irq_revoke};
    const InterruptRoute routes[]={{0xfee00000,0x20},{0xfee00004,0x21}};
    if (msix) {
        if (!ep.configure_msix(irq,routes,2) || !(s.config.ep[0x70/4]&0x80000000U) ||
            s.memory_table[0]!=0xfee00000 || s.memory_table[2]!=0x20 || s.memory_table[3] ||
            s.memory_table[4]!=0xfee00004 || s.memory_table[7] || s.memory_table[11]!=1)
            return false;
    } else {
        if (ep.configure_msi(irq,{0xfee00000,0x21},2) ||
            !ep.configure_msi(irq,{0xfee00000,0x20},4) ||
            (s.config.ep[0x60/4]&(0x71U<<16))!=(0x21U<<16) ||
            s.config.ep[0x64/4]!=0xfee00000 || s.config.ep[0x6c/4]!=0x20)
            return false;
    }
    s.deny_dma=true;
    const DmaAuthorization auth{&s,dma_verify,dma_revoke};
    if (ep.enable_dma(auth) || (s.config.ep[1]&4U)) return false;
    s.deny_dma=false;
    if (!ep.enable_dma(auth) || ep.phase()!=EndpointPhase::dma_ready ||
        !(s.config.ep[1]&4U) || !(s.config.root[1]&4U)) return false;
    if (!ep.stop() || ep.phase()!=EndpointPhase::stopped || s.config.ep[1]&7U ||
        s.config.root[1]&7U || s.memory_registers[atu_ctrl2/4] ||
        s.config.ep[4]!=0x80000004 || s.config.ep[5]!=1 || s.config.ep[6]!=0x90000008 ||
        !s.dma_revoked || !s.irq_revoked || s.dma_enabled_at_revoke || !s.clean()) return false;
    return port.stop();
}
// Cover all conventional MSI capabilities and every permitted subset.
inline bool maskable_case(u8 exponent,u8 count,bool wide,bool fail_write) noexcept {
    SimulatedPort s{}; prepare_fixture(s);
    s.config.ep[0x60/4]=0x01000005U|(static_cast<u32>(exponent)<<17)|(wide?1U<<23:0);
    s.msi_mask_offset=wide?0x70:0x6c;
    const u32 implemented=exponent==5?UINT32_MAX:((1U<<(1U<<exponent))-1U);
    s.msi_mask_implemented=implemented;
    s.msi_mask_writable=fail_write?implemented&~1U:implemented;
    // Non-zero and zero reserved bits ensure no writes change reserved state.
    const u32 reserved=0xa5a5a5a5U&~implemented;
    s.config.ep[s.msi_mask_offset/4]=reserved;
    RootPortSession port(s.io(),s.binding);
    if (!pcie_root_checks::make_ready(s,port)) return false;
    Inventory inv{}; if (discover_direct(port.reader(),0,inv)!=ProbeStatus::ok) return false;
    EndpointSession ep(port.bus(),inv.root.bdf,inv.functions[0]);
    if (!ep.prepare(s.binding.memory.window)) return false;
    const bool ok=ep.configure_msi({&s,irq_verify,irq_revoke},{0xfee00000,0x20},count);
    if (fail_write) return !ok && !(s.config.ep[1]&4U) && s.clean();
    const u32 selected=count==32?UINT32_MAX:(1U<<count)-1;
    return ok && s.config.ep[s.msi_mask_offset/4]==(reserved|(implemented&~selected)) &&
        ep.stop() && port.stop() && s.clean();
}
inline bool maskable_msi() noexcept {
    for (u8 exponent=0;exponent<=5;++exponent) {
        for (u8 requested=0;requested<=exponent;++requested)
            if (!maskable_case(exponent,static_cast<u8>(1U<<requested),true,false) ||
                !maskable_case(exponent,static_cast<u8>(1U<<requested),false,false)) return false;
    }
    return maskable_case(2,2,true,true);
}
inline bool failure_paths() noexcept {
    SimulatedPort s{}; prepare_fixture(s);
    {
        RootPortSession port(s.io(),s.binding);
        if (!pcie_root_checks::make_ready(s,port)) return false;
        Inventory inv{}; if (discover_direct(port.reader(),0,inv)!=ProbeStatus::ok) return false;
        EndpointSession ep(port.bus(),inv.root.bdf,inv.functions[0]);
        // Wrong memory aperture cannot become active; verified rollback.
        auto w=s.binding.memory.window; w.cpu_base+=0x100000;
        if (ep.prepare(w) || ep.phase()!=EndpointPhase::failed || s.config.ep[1]&7U ||
            s.config.ep[4]!=0x80000004 || !s.clean()) return false;
    }
    prepare_fixture(s);
    {
        RootPortSession port(s.io(),s.binding);
        if (!pcie_root_checks::make_ready(s,port)) return false;
        Inventory inv{}; if (discover_direct(port.reader(),0,inv)!=ProbeStatus::ok) return false;
        EndpointSession ep(port.bus(),inv.root.bdf,inv.functions[0]);
        // Unexpected preexisting mapping: never overwrite or claim recovery.
        s.memory_registers[atu_ctrl2/4]=atu_enable;
        if (ep.prepare(s.binding.memory.window) || ep.phase()!=EndpointPhase::quarantined ||
            port.phase()!=PortPhase::quarantined || !(s.memory_registers[atu_ctrl2/4]&atu_enable))
            return false;
    }
    prepare_fixture(s);
    {
        RootPortSession port(s.io(),s.binding);
        if (!pcie_root_checks::make_ready(s,port)) return false;
        Inventory inv{}; if (discover_direct(port.reader(),0,inv)!=ProbeStatus::ok) return false;
        EndpointSession ep(port.bus(),inv.root.bdf,inv.functions[0]);
        s.fail_config_write=true; s.fail_config_offset=0x10;
        if (ep.prepare(s.binding.memory.window) || ep.phase()!=EndpointPhase::quarantined ||
            s.config.ep[1]&7U || !s.clean()) return false;
    }
    prepare_fixture(s);
    {
        RootPortSession port(s.io(),s.binding);
        if (!pcie_root_checks::make_ready(s,port)) return false;
        Inventory inv{}; if (discover_direct(port.reader(),0,inv)!=ProbeStatus::ok) return false;
        EndpointSession ep(port.bus(),inv.root.bdf,inv.functions[0]);
        if (!ep.prepare(s.binding.memory.window) ||
            !ep.configure_msi({&s,irq_verify,irq_revoke},{0xfee00000,0x20},1) ||
            !ep.enable_dma({&s,dma_verify,dma_revoke})) return false;
        s.deny_revoke=true;
        if (ep.stop() || ep.phase()!=EndpointPhase::quarantined || !s.dma_revoked ||
            !s.irq_revoked || !(s.memory_registers[atu_ctrl2/4]&atu_enable) || !s.clean()) return false;
    }
    return true;
}

struct Cache {
    bool fail{}, quiet{};
    usize clears{}, publications{}, completions{};
    static bool clear(void* p,u64 address,u64 bytes) noexcept {
        auto& c=*static_cast<Cache*>(p); ++c.clears;
        return !(address&63) && bytes==256 && !c.fail;
    }
    static bool publish(void* p,u64,u64 bytes,flightos::memory::dma::Direction) noexcept {
        auto& c=*static_cast<Cache*>(p); ++c.publications; return bytes==256 && !c.fail;
    }
    static bool complete(void* p,u64,u64 bytes,flightos::memory::dma::Direction) noexcept {
        auto& c=*static_cast<Cache*>(p); ++c.completions; return bytes==256 && !c.fail;
    }
    static bool quiesced(void* p) noexcept { return static_cast<Cache*>(p)->quiet; }
};
inline bool dma_tests() noexcept {
    using namespace flightos::memory::dma;
    Cache cache{};
    const SyncOps ops{&cache,Cache::clear,Cache::publish,Cache::complete,Cache::quiesced};
    Pool<2> pool({0x80000000,0x100000,512,64},ops,256,UINT32_MAX);
    Buffer a{},b{},c{};
    if (!pool.valid() || !pool.allocate(128,a) || a.bus_address!=0x100000 ||
        !pool.allocate(256,b) || b.bus_address!=0x100100 || pool.allocate(1,c) ||
        !pool.publish(a.handle,Direction::to_device) || pool.release(a.handle) ||
        !pool.complete(a.handle,128) || !pool.release(a.handle)) return false;
    if (!pool.allocate(64,c) || c.handle.generation==a.handle.generation ||
        pool.publish(a.handle,Direction::from_device) ||
        !pool.publish(c.handle,Direction::from_device) ||
        pool.complete(c.handle,65) || pool.owner(c.handle)!=Owner::quarantined ||
        pool.reclaim_quarantined()) return false;
    if (!pool.publish(b.handle,Direction::bidirectional)) return false;
    pool.quarantine_outstanding();
    if (pool.owner(b.handle)!=Owner::quarantined || pool.release(b.handle)) return false;
    cache.quiet=true;
    if (!pool.reclaim_quarantined() || !pool.allocate(1,a) || !pool.allocate(2,b)) return false;
    cache.fail=true;
    if (pool.publish(a.handle,Direction::to_device) || pool.owner(a.handle)!=Owner::quarantined)
        return false;
    Pool<2> bad({0x80000000,0xfffffff0,512,64},ops,256,UINT32_MAX);
    return !bad.valid() && cache.publications>=4 && cache.clears>=5;
}
struct ReceiverMock {
    u32 regs[5]{}, events{};
    bool held{}, drained{}, fail_status{}, illegal{};
    static bool acquire(void* p) noexcept {
        auto& m=*static_cast<ReceiverMock*>(p);
        if (m.held) return false;
        m.held=true; return true;
    }
    static void release(void* p) noexcept { static_cast<ReceiverMock*>(p)->held=false; }
    static ReadResult read(void* p,u64 address) noexcept {
        auto& m=*static_cast<ReceiverMock*>(p);
        if (!m.held || address<0x1820 || address>0x1830 || (address&3U))
            return {ReadStatus::fault,0};
        return {ReadStatus::ok,m.regs[(address-0x1820)/4]};
    }
    static bool write(void* p,u64 address,u32 value) noexcept {
        auto& m=*static_cast<ReceiverMock*>(p);
        if (!m.held || address<0x1820 || address>0x1830 || (address&3U)) return false;
        if (address==0x1830) {
            if (m.fail_status) return false;
            m.regs[4]&=~value;
        } else m.regs[(address-0x1820)/4]=value;
        return true;
    }
    static bool wait(void*,u32) noexcept { return true; }
    static bool verify(void* p,Bdf b,u64 target) noexcept {
        return static_cast<ReceiverMock*>(p)->held && b.bus==1 && target==0x100000000ULL;
    }
    static bool drain(void* p) noexcept {
        auto& m=*static_cast<ReceiverMock*>(p); m.drained=true; return m.held;
    }
    static void event(void* p,u8 n) noexcept {
        auto& m=*static_cast<ReceiverMock*>(p); if (!m.held) m.illegal=true; m.events|=1U<<n;
    }
    RegisterIo io() noexcept { return {this,acquire,release,read,write,wait}; }
    ReceiverHooks hooks() noexcept { return {this,verify,drain,event}; }
};
inline bool receiver_tests() noexcept {
    ReceiverMock mock{};
    MsiReceiver rx(mock.io(),{0x1000,0x1000},mock.hooks());
    InterruptRoute routes[32]{};
    const Bdf requester{1,0,0};
    if (!rx.prepare(requester,InterruptMode::msi,0x100000000ULL,4,routes) ||
        mock.regs[0]!=0 || mock.regs[1]!=1 || mock.regs[2] || mock.regs[3]!=UINT32_MAX ||
        routes[3].data!=3 || rx.service()) return false;
    auto binding=rx.binding();
    if (!ReceiverMock::acquire(&mock)) return false;
    const bool bound=binding.verify(binding.context,requester,InterruptMode::msi,routes,4);
    ReceiverMock::release(&mock);
    if (!bound || mock.regs[2]!=15 || mock.regs[3]!=~15U) return false;
    mock.regs[4]=0b1011;
    if (!rx.service() || mock.events!=0b1011 || mock.regs[4] || mock.illegal) return false;
    if (!ReceiverMock::acquire(&mock)) return false;
    const bool revoked=binding.quiesce(binding.context,requester);
    ReceiverMock::release(&mock);
    if (!revoked || mock.regs[2] || mock.regs[3]!=UINT32_MAX || !mock.drained ||
        rx.state()!=ReceiverState::stopped) return false;
    ReceiverMock broken{};
    MsiReceiver failed(broken.io(),{0x1000,0x1000},broken.hooks());
    if (!failed.prepare(requester,InterruptMode::msi,0x100000000ULL,4,routes)) return false;
    auto other=failed.binding();
    if (!ReceiverMock::acquire(&broken)) return false;
    const bool activated=other.verify(other.context,requester,InterruptMode::msi,routes,4);
    ReceiverMock::release(&broken);
    if (!activated) return false;
    broken.regs[4]=1; broken.fail_status=true;
    return !failed.service() && failed.state()==ReceiverState::quarantined &&
        broken.regs[2]==0 && broken.regs[3]==UINT32_MAX && broken.drained && !broken.events;
}
inline bool run() noexcept { return success(false) && success(true) && failure_paths() && maskable_msi() && dma_tests() && receiver_tests(); }
}
