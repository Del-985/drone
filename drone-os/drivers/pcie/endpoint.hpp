#pragma once
#include "bus.hpp"

namespace flightos::pcie {
inline constexpr u16 command_io=1, command_memory=2, command_master=4, command_intx_disable=1U<<10;
struct BarAssignment {
    bool implemented{};
    BarKind kind{};
    Allocation allocation{};
};
struct EndpointLayout {
    Bdf bdf{};
    MemoryWindow window{};
    BarAssignment bars[6]{};
};
enum class EndpointPhase : u8 { idle, memory_ready, interrupts_ready, dma_ready, stopped, failed, quarantined };
struct InterruptRoute { u64 address{}; u32 data{}; };
enum class InterruptMode : u8 { none, msi, msix };
struct InterruptBinding {
    void* context{};
    // Platform validates/installs the routes for this specific requester and
    // confirms no previous handler or pending device interrupt can race setup.
    // False means no routes granted; a backend with uncertain cleanup must
    // retain/quarantine its resources independently and reject future grants.
    bool (*verify)(void*,Bdf,InterruptMode,const InterruptRoute*,u8) noexcept{};
    bool (*quiesce)(void*,Bdf) noexcept{};
};
struct DmaAuthorization {
    void* context{};
    // Verified platform isolation and cache/IOMMU mappings for this requester.
    // A successful callback is a contract, not an implementation of an IOMMU.
    bool (*verify)(void*,Bdf) noexcept{};
    bool (*quiesce_and_revoke)(void*,Bdf) noexcept{};
};
constexpr bool valid_endpoint_window(MemoryWindow w) noexcept {
    constexpr u64 granularity=1ULL<<20;
    return valid_window(w) && w.pci_base && w.cpu_base && w.pci_base<(1ULL<<32) &&
        w.bytes<=(1ULL<<32)-w.pci_base && !(w.pci_base&(granularity-1)) &&
        !(w.bytes&(granularity-1));
}
constexpr bool range_in_bar(const BarAssignment& bar,u64 offset,u64 bytes) noexcept {
    return bar.implemented && bytes && offset<bar.allocation.bytes &&
        bytes<=bar.allocation.bytes-offset;
}

class EndpointSession {
    BusOps ops_{};
    Bdf root_{};
    Function function_{};
    EndpointPhase phase_{EndpointPhase::idle};
    EndpointLayout layout_{};
    u16 root_command_{}, endpoint_command_{};
    u32 memory_bridge_{}, pref_bridge_{}, pref_base_hi_{}, pref_limit_hi_{};
    u32 saved_bars_[6]{};
    bool snapshot_{}, mapped_{}, changed_{};
    InterruptBinding irq_{};
    DmaAuthorization dma_{};
    InterruptMode mode_{InterruptMode::none};
    bool irq_owned_{}, dma_owned_{};

    static bool read32(const BusLease& b,Bdf dev,u16 offset,u32& v) noexcept {
        const auto r=b.read(dev,offset); v=r.value; return r.status==ReadStatus::ok;
    }
    bool same_device(const BusLease& b) const noexcept {
        u32 id{},sub{},hdr{};
        const auto dev=function_.bdf;
        return read32(b,dev,0,id) && id==(static_cast<u32>(function_.id.device)<<16|function_.id.vendor) &&
            read32(b,dev,0x2c,sub) && sub==(static_cast<u32>(function_.id.subsystem_device)<<16|function_.id.subsystem_vendor) &&
            read32(b,dev,0x0c,hdr) && (hdr&0x00ff0000U)==0;
    }
    bool interrupts_disabled(const BusLease& b) const noexcept {
        const auto& c=function_.capabilities;
        u32 cap{};
        if (c.msi_offset && (!valid_cap_offset(c.msi_offset) ||
            !read32(b,function_.bdf,c.msi_offset,cap) || static_cast<u8>(cap)!=5 || (cap&(1U<<16))))
            return false;
        if (c.msix_offset && (!valid_cap_offset(c.msix_offset) ||
            !read32(b,function_.bdf,c.msix_offset,cap) || static_cast<u8>(cap)!=0x11 || (cap&(1U<<31))))
            return false;
        return true;
    }
    bool restore_bars(const BusLease& b) noexcept {
        bool ok=true;
        // All decoding is off; preserve high halves before low halves.
        for (int i=5;i>=0;--i)
            if (!b.write_verify(function_.bdf,static_cast<u16>(0x10+4*i),saved_bars_[i])) ok=false;
        return ok;
    }
    bool snapshot(const BusLease& b) noexcept {
        u32 rc{},ec{},cls{},hdr{},buses{};
        if (!same_device(b) || !read32(b,root_,8,cls) || (cls>>16)!=0x0604 ||
            !read32(b,root_,12,hdr) || ((hdr>>16)&0x7fU)!=1 ||
            !read32(b,root_,0x18,buses) || static_cast<u8>(buses)!=root_.bus ||
            static_cast<u8>(buses>>8)!=function_.bdf.bus || static_cast<u8>(buses>>16)<function_.bdf.bus ||
            !read32(b,root_,4,rc) || !read32(b,function_.bdf,4,ec) ||
            ((rc|ec)&7U) || !read32(b,root_,0x20,memory_bridge_) ||
            !read32(b,root_,0x24,pref_bridge_) || !read32(b,root_,0x28,pref_base_hi_) ||
            !read32(b,root_,0x2c,pref_limit_hi_)) return false;
        root_command_=low16(rc); endpoint_command_=low16(ec);
        for (u16 i=0;i<6;++i)
            if (!read32(b,function_.bdf,static_cast<u16>(0x10+4*i),saved_bars_[i])) return false;
        Bar actual[6]{};
        if (!decode_bars(saved_bars_,actual)) return false;
        for (usize i=0;i<6;++i)
            if (actual[i].kind!=function_.bars[i].kind || actual[i].raw_low!=function_.bars[i].raw_low ||
                actual[i].raw_high!=function_.bars[i].raw_high) return false;
        if (!interrupts_disabled(b)) return false;
        snapshot_=true; return true;
    }
    bool disable_irq(const BusLease& b) noexcept {
        if (!irq_owned_) return true;
        const u8 off=mode_==InterruptMode::msi?function_.capabilities.msi_offset:function_.capabilities.msix_offset;
        u32 cap{};
        bool ok=same_device(b) && read32(b,function_.bdf,off,cap) &&
            static_cast<u8>(cap)==(mode_==InterruptMode::msi?5:0x11);
        if (ok) {
            if (mode_==InterruptMode::msi) cap&=~(1U<<16);
            else cap=(cap&~(1U<<31))|(1U<<30);
            ok=b.write_verify(function_.bdf,off,cap,mode_==InterruptMode::msi?1U<<16:3U<<30);
        }
        // The platform must stop accepting/dispatching these routes even if
        // the endpoint disappeared before its interrupt enable was cleared.
        const bool revoked=irq_.quiesce && irq_.quiesce(irq_.context,function_.bdf);
        if (ok && revoked) irq_owned_=false;
        return ok && revoked;
    }
    bool cleanup(const BusLease& b) noexcept {
        // Disable bus mastering before withdrawing DMA mappings or memory.
        bool ok=true;
        if (changed_) {
            const u16 quiet=static_cast<u16>((endpoint_command_&~7U)|command_intx_disable);
            if (!same_device(b) || !b.command(function_.bdf,quiet)) ok=false;
            if (!b.command(root_,static_cast<u16>(root_command_&~7U))) ok=false;
        }
        // Even if config access failed, independent isolation must revoke DMA.
        if (dma_owned_) {
            if (dma_.quiesce_and_revoke && dma_.quiesce_and_revoke(dma_.context,function_.bdf))
                dma_owned_=false;
            else ok=false;
        }
        if (!disable_irq(b)) ok=false;
        if (ok && snapshot_ && changed_) {
            if (!restore_bars(b)) ok=false;
            if (!b.write_verify(root_,0x20,memory_bridge_,0xfff0fff0U)) ok=false;
            if (!b.write_verify(root_,0x28,pref_base_hi_)) ok=false;
            if (!b.write_verify(root_,0x2c,pref_limit_hi_)) ok=false;
            if (!b.write_verify(root_,0x24,pref_bridge_,0xfff0fff0U)) ok=false;
        }
        // Retain memory mappings if mastering/interrupt cleanup is uncertain.
        if (ok && mapped_) {
            if (b.unmap()) mapped_=false;
            else ok=false;
        }
        layout_={};
        return ok;
    }
    bool abort(const BusLease& b) noexcept {
        phase_=cleanup(b)?EndpointPhase::failed:EndpointPhase::quarantined; return false;
    }
    bool size_and_plan(const BusLease& b,MemoryWindow window,EndpointLayout& result) noexcept {
        WindowAllocator allocator(window);
        result={}; result.bdf=function_.bdf; result.window=window;
        for (u16 i=0;i<6;++i) {
            const auto& bar=function_.bars[i];
            if (bar.kind==BarKind::continuation) continue;
            if (bar.kind==BarKind::io) return false;
            const bool wide=bar.kind==BarKind::memory64;
            const u16 off=static_cast<u16>(0x10+4*i);
            u32 lo{},hi{};
            // Both halves of a 64-bit BAR are probed together with decode off.
            if (!b.write(function_.bdf,off,UINT32_MAX) ||
                (wide && !b.write(function_.bdf,off+4,UINT32_MAX)) ||
                !read32(b,function_.bdf,off,lo) ||
                (wide && !read32(b,function_.bdf,off+4,hi))) return false;
            if (wide && !b.write_verify(function_.bdf,off+4,saved_bars_[i+1])) return false;
            if (!b.write_verify(function_.bdf,off,saved_bars_[i])) return false;
            const auto size=decode_memory_size(bar,lo,hi);
            if (size.status==SizeStatus::zero_mask) continue;
            if (size.status!=SizeStatus::implemented) return false;
            Allocation allocation{};
            if (!allocator.allocate(bar.kind,size.bytes,allocation)) return false;
            result.bars[i]={true,bar.kind,allocation};
        }
        for (const auto& bar:result.bars) if (bar.implemented) return true;
        return false;
    }
    bool program_bars(const BusLease& b,const EndpointLayout& result) noexcept {
        for (u16 i=0;i<6;++i) {
            const auto& bar=result.bars[i]; if (!bar.implemented) continue;
            const u16 off=static_cast<u16>(0x10+4*i);
            const u32 low=static_cast<u32>(bar.allocation.pci_address)|(saved_bars_[i]&0xfU);
            if (bar.kind==BarKind::memory64 &&
                !b.write_verify(function_.bdf,off+4,static_cast<u32>(bar.allocation.pci_address>>32)))
                return false;
            if (!b.write_verify(function_.bdf,off,low)) return false;
        }
        return true;
    }
    bool write_memory_verify(const BusLease& b,u64 address,u32 value) noexcept {
        if (!b.memory_write(address,value)) return false;
        const auto check=b.memory_read(address);
        return check.status==ReadStatus::ok && check.value==value;
    }
public:
    EndpointSession(BusOps ops,Bdf root,Function function) noexcept : ops_(ops),root_(root),function_(function) {}
    EndpointSession(const EndpointSession&)=delete;
    EndpointSession& operator=(const EndpointSession&)=delete;
    EndpointPhase phase() const noexcept { return phase_; }
    const EndpointLayout& layout() const noexcept { return layout_; }

    bool prepare(MemoryWindow window) noexcept {
        if (phase_!=EndpointPhase::idle || !valid_endpoint_window(window) ||
            !root_.valid() || root_.device || root_.function || function_.bdf.bus<=root_.bus ||
            function_.bdf.device || function_.bdf.function || function_.multifunction) return false;
        BusLease b(ops_);
        if (!b.held()) return false;
        if (!snapshot(b)) { phase_=EndpointPhase::failed; return false; }
        // Disable legacy INTx before modifying the endpoint.
        changed_=true;
        if (!b.command(function_.bdf,endpoint_command_|command_intx_disable)) return abort(b);
        EndpointLayout candidate{};
        if (!size_and_plan(b,window,candidate) || !same_device(b)) return abort(b);
        if (!b.map(window)) {
            // A failed map may have uncertain hardware ownership. Ask for
            // cleanup through the same backend before declaring the session safe.
            mapped_=true; return abort(b);
        }
        mapped_=true;
        const u64 limit=window.pci_base+window.bytes-1;
        const u32 bridge=static_cast<u32>((window.pci_base>>16)&0xfff0U)|(static_cast<u32>(limit)&0xfff00000U);
        // One below-4GiB non-prefetchable bridge aperture, including any
        // prefetchable BARs conservatively mapped as device memory. Disable the
        // separate prefetch window by placing its base above its limit.
        if (!b.write_verify(root_,0x28,0) || !b.write_verify(root_,0x2c,0) ||
            !b.write_verify(root_,0x24,0x0000fff0U,0xfff0fff0U) ||
            !b.write_verify(root_,0x20,bridge,0xfff0fff0U) ||
            !program_bars(b,candidate) ||
            !b.command(root_,root_command_|command_memory) ||
            !b.command(function_.bdf,endpoint_command_|command_memory|command_intx_disable) ||
            !same_device(b)) return abort(b);
        layout_=candidate; phase_=EndpointPhase::memory_ready; return true;
    }

    bool configure_msi(InterruptBinding binding,InterruptRoute route,u8 count) noexcept {
        const auto& c=function_.capabilities;
        if (phase_!=EndpointPhase::memory_ready || !c.msi_offset || !valid_cap_offset(c.msi_offset) ||
            !power_of_two(count) || count>32 || count>c.msi_max_vectors ||
            !route.address || (route.address&3U) || (!c.msi_64 && route.address>=1ULL<<32) ||
            route.data>0xffff || (route.data&(count-1U)) || !binding.verify || !binding.quiesce) return false;
        InterruptRoute routes[32]{};
        for (u8 i=0;i<count;++i) routes[i]={route.address,route.data+i};
        BusLease b(ops_); if (!b.held()) return false;
        if (!same_device(b) || !interrupts_disabled(b)) return abort(b);
        if (!binding.verify(binding.context,function_.bdf,InterruptMode::msi,routes,count)) return false;
        irq_=binding; mode_=InterruptMode::msi; irq_owned_=true;
        u32 cap{};
        const auto dev=function_.bdf; const u16 off=c.msi_offset;
        if (!read32(b,dev,off,cap) || static_cast<u8>(cap)!=5 || (cap&(1U<<16)) ||
            ((cap&(1U<<23))!=0)!=c.msi_64 || ((cap>>17)&7U)>5 ||
            (static_cast<u32>(1U)<<((cap>>17)&7U))<count)
            return abort(b);
        const bool maskable=(cap&(1U<<24))!=0;
        const u16 data_off=static_cast<u16>(off+(c.msi_64?12:8));
        const u16 mask_off=static_cast<u16>(off+(c.msi_64?16:12));
        if (static_cast<u32>(data_off)+4>256 || (maskable && static_cast<u32>(mask_off)+8>256))
            return abort(b);
        // Modify and verify implemented mask bits only. Keep the original
        // reserved bits even when they are not zero.
        const u32 capable=(cap>>17)&7U;
        const u32 implemented=capable==5?UINT32_MAX:((1U<<(1U<<capable))-1U);
        u32 saved_mask{};
        if (maskable && !read32(b,dev,mask_off,saved_mask)) return abort(b);
        const u32 reserved=saved_mask&~implemented;
        const u32 selected=count==32?UINT32_MAX:((1U<<count)-1U);
        u8 mme=0; for (u8 n=count;n>1;n>>=1) ++mme;
        const u32 configured=(cap&~(0x71U<<16))|(static_cast<u32>(mme)<<20);
        if ((maskable && !b.write_verify(dev,mask_off,reserved|implemented,implemented)) ||
            !b.write_verify(dev,off+4,static_cast<u32>(route.address)) ||
            (c.msi_64 && !b.write_verify(dev,off+8,static_cast<u32>(route.address>>32))) ||
            !b.write_verify(dev,data_off,route.data,0xffffU) ||
            !b.write_verify(dev,off,configured|(1U<<16),0x71U<<16) ||
            (maskable && !b.write_verify(dev,mask_off,reserved|(implemented&~selected),implemented)))
            return abort(b);
        phase_=EndpointPhase::interrupts_ready; return true;
    }

    bool configure_msix(InterruptBinding binding,const InterruptRoute* routes,u8 count) noexcept {
        const auto& c=function_.capabilities;
        if (phase_!=EndpointPhase::memory_ready || !c.msix_offset ||
            !valid_cap_offset(c.msix_offset) || c.msix_offset>0xf4 || !routes ||
            !count || count>32 || count>c.msix_vectors || c.msix_vectors>2048 ||
            c.msix_table_bar>5 || c.msix_pba_bar>5 || !binding.verify || !binding.quiesce) return false;
        const auto& table=layout_.bars[c.msix_table_bar];
        const auto& pending=layout_.bars[c.msix_pba_bar];
        const u64 table_bytes=static_cast<u64>(c.msix_vectors)*16;
        const u64 pending_bytes=((static_cast<u64>(c.msix_vectors)+63)/64)*8;
        if (!range_in_bar(table,c.msix_table_offset,table_bytes) ||
            !range_in_bar(pending,c.msix_pba_offset,pending_bytes)) return false;
        if (c.msix_table_bar==c.msix_pba_bar &&
            static_cast<u64>(c.msix_table_offset)<static_cast<u64>(c.msix_pba_offset)+pending_bytes &&
            static_cast<u64>(c.msix_pba_offset)<static_cast<u64>(c.msix_table_offset)+table_bytes) return false;
        for (u8 i=0;i<count;++i) if (!routes[i].address || (routes[i].address&3U)) return false;
        BusLease b(ops_); if (!b.held()) return false;
        if (!same_device(b) || !interrupts_disabled(b)) return abort(b);
        if (!binding.verify(binding.context,function_.bdf,InterruptMode::msix,routes,count)) return false;
        irq_=binding; mode_=InterruptMode::msix; irq_owned_=true;
        u32 cap{},table_reg{},pba_reg{};
        const auto dev=function_.bdf; const u16 off=c.msix_offset;
        if (!read32(b,dev,off,cap) || static_cast<u8>(cap)!=0x11 ||
            (cap&(1U<<31)) || ((cap>>16)&0x7ffU)+1!=c.msix_vectors ||
            !read32(b,dev,off+4,table_reg) || table_reg!=(c.msix_table_offset|c.msix_table_bar) ||
            !read32(b,dev,off+8,pba_reg) || pba_reg!=(c.msix_pba_offset|c.msix_pba_bar) ||
            !b.write_verify(dev,off,cap|(1U<<30),3U<<30)) return abort(b);
        const u64 base=table.allocation.cpu_address+c.msix_table_offset;
        for (u16 i=0;i<c.msix_vectors;++i)
            if (!write_memory_verify(b,base+static_cast<u64>(i)*16+12,1)) return abort(b);
        for (u8 i=0;i<count;++i) {
            const u64 entry=base+static_cast<u64>(i)*16;
            if (!write_memory_verify(b,entry,static_cast<u32>(routes[i].address)) ||
                !write_memory_verify(b,entry+4,static_cast<u32>(routes[i].address>>32)) ||
                !write_memory_verify(b,entry+8,routes[i].data) ||
                !write_memory_verify(b,entry+12,0)) return abort(b);
        }
        if (!b.write_verify(dev,off,(cap|(1U<<31))&~(1U<<30),3U<<30)) return abort(b);
        phase_=EndpointPhase::interrupts_ready; return true;
    }

    bool enable_dma(DmaAuthorization authorization) noexcept {
        if (phase_!=EndpointPhase::interrupts_ready || !authorization.verify ||
            !authorization.quiesce_and_revoke) return false;
        BusLease b(ops_); if (!b.held()) return false;
        if (!authorization.verify(authorization.context,function_.bdf)) return false;
        dma_=authorization; dma_owned_=true;
        if (!same_device(b) || !b.command(root_,root_command_|command_memory|command_master) ||
            !b.command(function_.bdf,endpoint_command_|command_memory|command_master|command_intx_disable))
            return abort(b);
        phase_=EndpointPhase::dma_ready; return true;
    }
    bool stop() noexcept {
        if (phase_!=EndpointPhase::memory_ready && phase_!=EndpointPhase::interrupts_ready &&
            phase_!=EndpointPhase::dma_ready) return false;
        BusLease b(ops_); if (!b.held()) return false;
        phase_=cleanup(b)?EndpointPhase::stopped:EndpointPhase::quarantined;
        return phase_==EndpointPhase::stopped;
    }
};
}
