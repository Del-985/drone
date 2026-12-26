#pragma once
#include "s32g3.hpp"
#include "bus.hpp"

namespace flightos::pcie::s32g3 {
// The callbacks must provide ordered device accesses, recoverable fault handling,
// bounded execution and exclusive ownership of the entire port + iATU aperture.
// An ordinary volatile pointer read cannot satisfy this contract on S32G3.
struct RegisterIo {
    void* context{};
    bool (*acquire)(void*) noexcept{};
    void (*release)(void*) noexcept{};
    ReadResult (*read32)(void*,u64) noexcept{};
    bool (*write32)(void*,u64,u32) noexcept{};
    bool (*wait_us)(void*,u32) noexcept{};
    constexpr bool valid() const noexcept {
        return acquire && release && read32 && write32 && wait_us;
    }
};

class PortLock {
    const RegisterIo& io_;
    bool held_;
public:
    explicit PortLock(const RegisterIo& io) noexcept : io_(io),
        held_(io.valid() && io.acquire(io.context)) {}
    ~PortLock() { if (held_) io_.release(io_.context); }
    PortLock(const PortLock&) = delete;
    PortLock& operator=(const PortLock&) = delete;
    bool held() const noexcept { return held_; }
};

// These constants describe the public S32G controller and DesignWare unrolled
// register layouts. Binding them to a specific hardware revision is a separate
// platform step, not inferred from raw addresses.
inline constexpr u32 general_control1 = 0x50, general_control3 = 0x58;
inline constexpr u32 device_type_mask = 0xf, root_port_type = 4, ltssm_enable = 1;
inline constexpr u32 port_debug1 = 0x72c, link_up = 1U<<4, in_training = 1U<<29;
inline constexpr u32 atu_stride = 0x200, atu_ctrl1 = 0, atu_ctrl2 = 4,
    atu_base_lo = 8, atu_base_hi = 0xc, atu_limit_lo = 0x10,
    atu_target_lo = 0x14, atu_target_hi = 0x18, atu_limit_hi = 0x20;
inline constexpr u32 atu_enable = 1U<<31, cfg0_tlp_type = 4;

struct MemoryBinding {
    MemoryWindow window{};
    u64 parent_base{};
    u8 region{};
};
struct PreparedPort {
    Resources resources{};
    u8 root_bus{}, secondary{}, outbound_region{}, outbound_count{};
    // The DesignWare parent-bus address may differ from the CPU aperture.
    // Obtained from the verified platform mapping, not inferred from the DT.
    u64 parent_config_base{};
    u32 region_alignment{};
    bool unrolled_with_upper_limit{};
    MemoryBinding memory{}; // optional, independently reserved outbound region
};
constexpr bool valid_region(Region r,u64 need) noexcept {
    return r.base && !(r.base & 3) && r.length >= need &&
        r.base <= UINT64_MAX - (r.length - 1);
}
constexpr bool disjoint(Region a,Region b) noexcept {
    return a.base < b.base ? a.length <= b.base-a.base : b.length <= a.base-b.base;
}
constexpr bool valid_binding(const PreparedPort& p) noexcept {
    const auto& r = p.resources;
    const u64 atu_end = static_cast<u64>(p.outbound_region)*atu_stride+atu_limit_hi+4;
    if (p.secondary <= p.root_bus || p.outbound_region >= p.outbound_count ||
        !p.unrolled_with_upper_limit || p.region_alignment < 4096 ||
        (p.region_alignment & (p.region_alignment-1)) ||
        !valid_region(r.dbi,4096) || !valid_region(r.control,general_control3+4) ||
        !valid_region(r.atu,atu_end) || !valid_region(r.config,4096) ||
        !p.parent_config_base || (p.parent_config_base & (p.region_alignment-1)) ||
        (r.config.base & 0xfff) || p.region_alignment > r.config.length ||
        p.region_alignment > 0x10000 ||
        p.parent_config_base > UINT64_MAX-(p.region_alignment-1) ||
        (p.parent_config_base >> 32) != ((p.parent_config_base+p.region_alignment-1)>>32))
        return false;
    const Region checked[] = {r.dbi,r.control,r.atu,r.config};
    for (usize i=0;i<4;++i)
        for (usize j=i+1;j<4;++j)
            if (!disjoint(checked[i],checked[j])) return false;
    return true;
}

constexpr bool valid_memory_binding(const PreparedPort& p) noexcept {
    const auto& m=p.memory; const auto& w=m.window;
    constexpr u64 granularity=1ULL<<20;
    if (!valid_binding(p) || !valid_window(w) || !w.pci_base || !w.cpu_base || !m.parent_base ||
        w.pci_base>= (1ULL<<32) || w.bytes>(1ULL<<32)-w.pci_base ||
        (w.pci_base&(granularity-1)) || (w.bytes&(granularity-1)) ||
        (w.cpu_base&(p.region_alignment-1)) || (m.parent_base&(p.region_alignment-1)) ||
        m.parent_base>UINT64_MAX-(w.bytes-1) ||
        (m.parent_base>>32)!=((m.parent_base+w.bytes-1)>>32) ||
        m.region==p.outbound_region || m.region>=p.outbound_count ||
        p.resources.atu.length<static_cast<u64>(m.region)*atu_stride+atu_limit_hi+4)
        return false;
    const Region cpu{w.cpu_base,w.bytes};
    const Region checked[]={p.resources.dbi,p.resources.control,p.resources.atu,p.resources.config};
    for (const auto& r:checked) if (!disjoint(cpu,r)) return false;
    return disjoint({m.parent_base,w.bytes},{p.parent_config_base,p.region_alignment});
}

enum class PortPhase : u8 { idle, training, settling, ready, failed, quarantined };
enum class PortFault : u8 { none, invalid_binding, not_quiescent, registers, training_timeout,
    clock_regression, link_lost, atu_timeout, atu_not_owned, configuration_io, cancelled };

class RootPortSession {
    RegisterIo io_{};
    PreparedPort port_{};
    PortPhase phase_{PortPhase::idle};
    PortFault fault_{PortFault::none};
    u64 start_ms_{}, last_ms_{}, up_ms_{}, timeout_ms_{};
    bool memory_active_{};
    // Caller must not mutate or destroy the session concurrently with a read.
    // Lifecycle methods and reads use the same platform lock.
    static constexpr u32 settle_ms = 100;
    static constexpr u32 atu_attempts = 5, atu_pause_us = 9000;

    bool reg(u64 address,u32& value) const noexcept {
        const auto result = io_.read32(io_.context,address);
        value = result.value;
        return result.status == ReadStatus::ok && value != UINT32_MAX;
    }
    bool put(u64 address,u32 value) const noexcept {
        return io_.write32(io_.context,address,value);
    }
    u64 ctrl(u32 offset) const noexcept { return port_.resources.control.base+offset; }
    u64 dbi(u32 offset) const noexcept { return port_.resources.dbi.base+offset; }
    u64 atu_at(u8 region,u32 offset) const noexcept {
        return port_.resources.atu.base+static_cast<u64>(region)*atu_stride+offset;
    }
    u64 atu(u32 offset) const noexcept { return atu_at(port_.outbound_region,offset); }
    bool observe_link(bool& up) const noexcept {
        u32 value{};
        if (!reg(dbi(port_debug1),value)) return false;
        up = (value & (link_up|in_training)) == link_up;
        return true;
    }
    bool set_training(bool enable) const noexcept {
        u32 old{}, check{};
        if (!reg(ctrl(general_control3),old)) return false;
        const u32 value = enable ? (old|ltssm_enable) : (old&~ltssm_enable);
        return put(ctrl(general_control3),value) && reg(ctrl(general_control3),check) &&
            ((check & ltssm_enable)!=0)==enable;
    }
    bool wait_region(u8 region,bool enabled) const noexcept {
        for (u32 attempt=0;attempt<atu_attempts;++attempt) {
            u32 value{};
            if (!reg(atu_at(region,atu_ctrl2),value)) return false;
            if (((value & atu_enable)!=0)==enabled) return true;
            if (attempt+1<atu_attempts && !io_.wait_us(io_.context,atu_pause_us)) return false;
        }
        return false;
    }
    bool disable_region(u8 region) const noexcept {
        return put(atu_at(region,atu_ctrl2),0) && wait_region(region,false);
    }
    bool disable_atu() const noexcept { return disable_region(port_.outbound_region); }
    bool close_memory() noexcept {
        if (!memory_active_) return true;
        if (!disable_region(port_.memory.region)) return false;
        memory_active_=false; return true;
    }
    void fail(PortFault reason,bool stop_training) noexcept {
        fault_ = reason;
        phase_ = PortPhase::failed;
        if (stop_training) {
            const bool closed=close_memory();
            if (!set_training(false) || !closed) phase_=PortPhase::quarantined;
        }
    }
    void quarantine(PortFault reason) noexcept {
        fault_ = reason; phase_ = PortPhase::quarantined;
        // Best effort only. An uncertain region or link is never reused here.
        (void)close_memory();
        (void)set_training(false);
    }
    bool matches(u64 address,u32 expected) const noexcept {
        const auto value = io_.read32(io_.context,address);
        return value.status==ReadStatus::ok && value.value==expected;
    }
    bool program_region(u8 region,u32 type,u64 base,u64 bytes,u64 target) noexcept {
        const u64 limit=base+bytes-1;
        const u32 values[]={type,static_cast<u32>(base),static_cast<u32>(base>>32),
            static_cast<u32>(limit),static_cast<u32>(limit>>32),
            static_cast<u32>(target),static_cast<u32>(target>>32)};
        const u32 offsets[]={atu_ctrl1,atu_base_lo,atu_base_hi,atu_limit_lo,atu_limit_hi,
            atu_target_lo,atu_target_hi};
        for (usize i=0;i<7;++i) if (!put(atu_at(region,offsets[i]),values[i])) return false;
        for (usize i=0;i<7;++i) if (!matches(atu_at(region,offsets[i]),values[i])) return false;
        return put(atu_at(region,atu_ctrl2),atu_enable) && wait_region(region,true);
    }
    bool program_atu(u32 target) noexcept {
        return program_region(port_.outbound_region,cfg0_tlp_type,port_.parent_config_base,
                              port_.region_alignment,target);
    }
    bool map_locked(MemoryWindow w) noexcept {
        if (phase_!=PortPhase::ready || memory_active_ || !valid_memory_binding(port_)) return false;
        const auto& m=port_.memory;
        if (w.cpu_base!=m.window.cpu_base || w.pci_base!=m.window.pci_base || w.bytes!=m.window.bytes)
            return false;
        bool up{}; u32 value{};
        if (!observe_link(up) || !up) { fail(PortFault::link_lost,true); return false; }
        if (!reg(atu_at(m.region,atu_ctrl2),value) || (value&atu_enable)) {
            quarantine(PortFault::atu_not_owned); return false;
        }
        // Track ownership before programming, so a failed enable is also cleaned up.
        memory_active_=true;
        if (!program_region(m.region,0,m.parent_base,w.bytes,w.pci_base)) {
            if (!close_memory()) quarantine(PortFault::atu_timeout);
            else fail(PortFault::atu_timeout,true);
            return false;
        }
        return true;
    }
    bool unmap_locked() noexcept {
        if (!close_memory()) { quarantine(PortFault::atu_timeout); return false; }
        return phase_!=PortPhase::quarantined;
    }
    ReadResult memory_locked(u64 address,bool writing,u32 value) noexcept {
        if (phase_!=PortPhase::ready || !memory_active_ || (address&3U) ||
            !memory_contains(port_.memory.window,address,4)) return {ReadStatus::invalid_argument,0};
        bool up{};
        if (!observe_link(up) || !up) {
            fail(PortFault::link_lost,true); return {ReadStatus::link_down,0};
        }
        const auto result=writing ? ReadResult{put(address,value)?ReadStatus::ok:ReadStatus::fault,0} :
            io_.read32(io_.context,address);
        if (!observe_link(up) || !up) {
            fail(PortFault::link_lost,true); return {ReadStatus::link_down,0};
        }
        if (result.status!=ReadStatus::ok) fail(PortFault::configuration_io,true);
        return result;
    }
    ReadResult transfer_locked(Bdf bdf,u16 offset,bool writing=false,u32 value=0) noexcept {
        if (phase_ != PortPhase::ready) return {ReadStatus::link_down,0};
        ConfigAccess access{};
        if (!plan_direct_access(port_.resources,port_.root_bus,port_.secondary,bdf,offset,access))
            return {ReadStatus::invalid_argument,0};
        bool up{};
        if (!observe_link(up) || !up) {
            fail(PortFault::link_lost,true); return {ReadStatus::link_down,0};
        }
        if (access.route == Route::dbi) {
            const auto result = writing ? ReadResult{put(access.cpu_address,value)?ReadStatus::ok:ReadStatus::fault,0} :
                io_.read32(io_.context,access.cpu_address);
            if (result.status == ReadStatus::fault) fail(PortFault::configuration_io,true);
            return result;
        }
        u32 control{};
        if (!reg(atu(atu_ctrl2),control) || (control & atu_enable)) {
            // Do not overwrite an active or unreadable region.
            quarantine(PortFault::atu_not_owned); return {ReadStatus::fault,0};
        }
        if (!program_atu(access.target)) {
            if (!disable_atu()) quarantine(PortFault::atu_timeout);
            else fail(PortFault::atu_timeout,true);
            return {ReadStatus::fault,0};
        }
        // Link can fall between this observation and the aperture read. Only a
        // fault-aware platform backend can contain the resulting bus error.
        const bool confirmed = observe_link(up) && up;
        const ReadResult result = confirmed ? (writing ? ReadResult{put(access.cpu_address,value)?ReadStatus::ok:ReadStatus::fault,0} :
            io_.read32(io_.context,access.cpu_address)) : ReadResult{ReadStatus::link_down,0};
        if (!disable_atu()) {
            quarantine(PortFault::atu_timeout); return {ReadStatus::fault,0};
        }
        if (!observe_link(up) || !up || !confirmed || result.status == ReadStatus::link_down) {
            fail(PortFault::link_lost,true); return {ReadStatus::link_down,0};
        }
        if (result.status == ReadStatus::fault || result.status == ReadStatus::invalid_argument) {
            fail(PortFault::configuration_io,true); return {ReadStatus::fault,0};
        }
        return result;
    }
    static ReadResult dispatch(void* context,Bdf bdf,u16 offset) noexcept {
        auto& self = *static_cast<RootPortSession*>(context);
        PortLock lock(self.io_);
        if (!lock.held()) return {ReadStatus::retry,0};
        return self.transfer_locked(bdf,offset);
    }
public:
    RootPortSession(RegisterIo io,PreparedPort port) noexcept : io_(io),port_(port) {}
    RootPortSession(const RootPortSession&) = delete;
    RootPortSession& operator=(const RootPortSession&) = delete;
    // Inspect these only from the serialized lifecycle context.
    PortPhase phase() const noexcept { return phase_; }
    PortFault fault() const noexcept { return fault_; }
    ConfigReader reader() noexcept { return {this,dispatch}; }
    // The caller owns the lease and must serialize the complete provisioning
    // sequence. Never mix this raw lease with reader() while it is held.
    BusOps bus() noexcept {
        return {this,
            [](void* p) noexcept { auto& s=*static_cast<RootPortSession*>(p); return s.io_.valid() && s.io_.acquire(s.io_.context); },
            [](void* p) noexcept { auto& s=*static_cast<RootPortSession*>(p); s.io_.release(s.io_.context); },
            [](void* p,Bdf b,u16 o) noexcept { return static_cast<RootPortSession*>(p)->transfer_locked(b,o); },
            [](void* p,Bdf b,u16 o,u32 v) noexcept { return static_cast<RootPortSession*>(p)->transfer_locked(b,o,true,v).status==ReadStatus::ok; },
            [](void* p,MemoryWindow w) noexcept { return static_cast<RootPortSession*>(p)->map_locked(w); },
            [](void* p) noexcept { return static_cast<RootPortSession*>(p)->unmap_locked(); },
            [](void* p,u64 a) noexcept { return static_cast<RootPortSession*>(p)->memory_locked(a,false,0); },
            [](void* p,u64 a,u32 v) noexcept { return static_cast<RootPortSession*>(p)->memory_locked(a,true,v).status==ReadStatus::ok; }};
    }

    // The platform must first prepare clocks, SerDes, reference clock, endpoint
    // power/reset, Gen3/equalization settings, fault containment and DMA isolation.
    // This session accepts only a quiescent root with decoding/mastering disabled.
    bool begin(u64 now_ms,u64 timeout_ms=2000) noexcept {
        PortLock lock(io_);
        if (!lock.held() || phase_ != PortPhase::idle) return false;
        if (!valid_binding(port_) || timeout_ms<=settle_ms) {
            fail(PortFault::invalid_binding,false); return false;
        }
        u32 gen{}, ltssm{}, debug{}, command{}, cls{}, hdr{}, bus{}, control{};
        if (!reg(ctrl(general_control1),gen) || !reg(ctrl(general_control3),ltssm) ||
            !reg(dbi(port_debug1),debug) || !reg(atu(atu_ctrl2),control)) {
            fail(PortFault::registers,false); return false;
        }
        if ((ltssm & ltssm_enable) || (debug & (link_up|in_training)) || (control & atu_enable)) {
            fail(PortFault::not_quiescent,false); return false;
        }
        // Preserve the platform-selected reference-clock mode and other fields.
        if (!put(ctrl(general_control1),(gen&~device_type_mask)|root_port_type) ||
            !reg(ctrl(general_control1),gen) || (gen&device_type_mask)!=root_port_type ||
            !reg(dbi(4),command) || !reg(dbi(8),cls) || !reg(dbi(12),hdr) ||
            !reg(dbi(0x18),bus)) {
            fail(PortFault::registers,false); return false;
        }
        if ((command & 7U) || (cls>>16)!=0x0604 || ((hdr>>16)&0x7fU)!=1) {
            fail(PortFault::not_quiescent,false); return false;
        }
        // One downstream bus only. Preserve secondary latency timer.
        const u32 desired = (bus&0xff000000U) | (static_cast<u32>(port_.secondary)<<16) |
            (static_cast<u32>(port_.secondary)<<8) | port_.root_bus;
        if (!put(dbi(0x18),desired) || !reg(dbi(0x18),bus) || bus!=desired) {
            fail(PortFault::registers,false); return false;
        }
        if (!set_training(true)) {
            fail(PortFault::registers,true); return false;
        }
        timeout_ms_=timeout_ms; start_ms_=last_ms_=now_ms; phase_=PortPhase::training;
        return true;
    }
    bool poll(u64 now_ms) noexcept {
        PortLock lock(io_);
        if (!lock.held() || (phase_!=PortPhase::training && phase_!=PortPhase::settling &&
                            phase_!=PortPhase::ready)) return false;
        if (now_ms<last_ms_) { fail(PortFault::clock_regression,true); return false; }
        last_ms_=now_ms;
        if (phase_!=PortPhase::ready && now_ms-start_ms_>=timeout_ms_) {
            fail(PortFault::training_timeout,true); return false;
        }
        bool up{};
        if (!observe_link(up)) { fail(PortFault::registers,true); return false; }
        if (!up) {
            if (phase_==PortPhase::ready) { fail(PortFault::link_lost,true); return false; }
            phase_=PortPhase::training;
        } else if (phase_==PortPhase::training) {
            up_ms_=now_ms; phase_=PortPhase::settling;
        } else if (phase_==PortPhase::settling && now_ms-up_ms_>=settle_ms) {
            phase_=PortPhase::ready;
        }
        return true;
    }
    // The session is single-use. A new, independently verified handoff is
    // required after failure/cancellation, especially after quarantine.
    bool stop() noexcept {
        PortLock lock(io_);
        if (!lock.held() || (phase_!=PortPhase::training && phase_!=PortPhase::settling &&
                            phase_!=PortPhase::ready)) return false;
        fail(PortFault::cancelled,true);
        return phase_!=PortPhase::quarantined;
    }
};
}
