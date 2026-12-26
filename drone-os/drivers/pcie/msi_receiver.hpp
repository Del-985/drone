#pragma once
#include "root_port.hpp"
#include "endpoint.hpp"

namespace flightos::pcie::s32g3 {
// DesignWare integrated MSI receive controller, first 32-vector bank only.
// Board adapter must reserve the target address and verify the actual receive
// path, GIC parent IRQ and that every other bank is disabled.
inline constexpr u32 msi_addr_lo=0x820, msi_addr_hi=0x824, msi_enable0=0x828,
    msi_mask0=0x82c, msi_status0=0x830;
struct ReceiverHooks {
    void* context{};
    bool (*verify_platform)(void*,Bdf,u64) noexcept{};
    bool (*mask_parent_and_drain)(void*) noexcept{};
    void (*event)(void*,u8) noexcept{};
};
enum class ReceiverState : u8 { idle, prepared, active, stopped, quarantined };
class MsiReceiver {
    RegisterIo io_{};
    Region dbi_{};
    ReceiverHooks hooks_{};
    Bdf requester_{};
    InterruptMode mode_{};
    u64 target_{};
    u8 count_{};
    ReceiverState state_{ReceiverState::idle};
    static constexpr u32 vector_mask(u8 count) noexcept {
        return count==32?UINT32_MAX:((1U<<count)-1U);
    }
    bool put(u32 offset,u32 value) noexcept { return io_.write32(io_.context,dbi_.base+offset,value); }
    bool get(u32 offset,u32& value) noexcept {
        const auto r=io_.read32(io_.context,dbi_.base+offset);
        value=r.value; return r.status==ReadStatus::ok;
    }
    bool write_verify(u32 offset,u32 value) noexcept {
        u32 actual{};
        return put(offset,value) && get(offset,actual) && actual==value;
    }
    bool quiet() noexcept {
        // Attempt independent steps even if one fails; never claim quiescence
        // from an unverified mask or failed external interrupt drain.
        bool ok=write_verify(msi_mask0,UINT32_MAX);
        if (!write_verify(msi_enable0,0)) ok=false;
        if (!put(msi_status0,UINT32_MAX)) ok=false; // W1C, no RMW
        u32 pending{};
        if (!get(msi_status0,pending) || pending) ok=false;
        if (!hooks_.mask_parent_and_drain(hooks_.context)) ok=false;
        state_=ok?ReceiverState::stopped:ReceiverState::quarantined;
        return ok;
    }
    static bool verify(void* p,Bdf bdf,InterruptMode mode,const InterruptRoute* routes,u8 count) noexcept {
        auto& s=*static_cast<MsiReceiver*>(p);
        // Called only under the exact same RegisterIo port lock by BusLease.
        if (s.state_!=ReceiverState::prepared || bdf.bus!=s.requester_.bus ||
            bdf.device!=s.requester_.device || bdf.function!=s.requester_.function ||
            mode!=s.mode_ || count!=s.count_ || !routes) return false;
        for (u8 i=0;i<count;++i) if (routes[i].address!=s.target_ || routes[i].data!=i) return false;
        const auto mask=vector_mask(count);
        if (!s.write_verify(msi_enable0,mask) || !s.write_verify(msi_mask0,~mask)) {
            (void)s.quiet(); return false;
        }
        s.state_=ReceiverState::active; return true;
    }
    static bool revoke(void* p,Bdf bdf) noexcept {
        auto& s=*static_cast<MsiReceiver*>(p);
        if (bdf.bus!=s.requester_.bus || bdf.device!=s.requester_.device ||
            bdf.function!=s.requester_.function) return false;
        return s.quiet();
    }
public:
    MsiReceiver(RegisterIo io,Region dbi,ReceiverHooks hooks) noexcept :
        io_(io),dbi_(dbi),hooks_(hooks) {}
    MsiReceiver(const MsiReceiver&)=delete;
    MsiReceiver& operator=(const MsiReceiver&)=delete;
    ReceiverState state() const noexcept { return state_; }
    bool prepare(Bdf requester,InterruptMode mode,u64 target,u8 count,InterruptRoute (&routes)[32]) noexcept {
        for (auto& r:routes) r={};
        if (state_!=ReceiverState::idle || !requester.valid() || !count || count>32 ||
            (mode!=InterruptMode::msi && mode!=InterruptMode::msix) ||
            (mode==InterruptMode::msi && !power_of_two(count)) || !target || (target&3U) ||
            !valid_region(dbi_,msi_status0+4) || !hooks_.verify_platform ||
            !hooks_.mask_parent_and_drain || !hooks_.event) return false;
        PortLock lock(io_); if (!lock.held()) return false;
        if (!hooks_.verify_platform(hooks_.context,requester,target)) return false;
        requester_=requester; mode_=mode; count_=count; target_=target;
        u32 pending{};
        if (!write_verify(msi_mask0,UINT32_MAX) || !write_verify(msi_enable0,0) ||
            !put(msi_status0,UINT32_MAX) || !get(msi_status0,pending) || pending ||
            !write_verify(msi_addr_lo,static_cast<u32>(target)) ||
            !write_verify(msi_addr_hi,static_cast<u32>(target>>32))) {
            (void)quiet(); state_=ReceiverState::quarantined; return false;
        }
        for (u8 i=0;i<count;++i) routes[i]={target,i};
        state_=ReceiverState::prepared; return true;
    }
    // The caller installs the parent interrupt before binding. This callback
    // requires the endpoint's lease to use the same port lock; it never reacquires.
    InterruptBinding binding() noexcept { return {this,verify,revoke}; }
    // Foreground or IRQ dispatcher must arrange nonblocking acquisition and
    // parent IRQ handling on contention. Callback only queues/marks work and
    // must not take this lock, touch the endpoint, or perform blocking I/O.
    bool service() noexcept {
        PortLock lock(io_); if (!lock.held() || state_!=ReceiverState::active) return false;
        u32 pending{};
        if (!get(msi_status0,pending)) { (void)quiet(); state_=ReceiverState::quarantined; return false; }
        pending &= vector_mask(count_);
        // Acknowledge snapshot before dispatch; MSI notifications may coalesce.
        if (pending && !put(msi_status0,pending)) {
            (void)quiet(); state_=ReceiverState::quarantined; return false;
        }
        for (u8 i=0;i<count_;++i) if (pending&(1U<<i)) hooks_.event(hooks_.context,i);
        return true;
    }
    bool stop() noexcept {
        PortLock lock(io_);
        if (!lock.held() || (state_!=ReceiverState::active && state_!=ReceiverState::prepared)) return false;
        return quiet();
    }
};
}
