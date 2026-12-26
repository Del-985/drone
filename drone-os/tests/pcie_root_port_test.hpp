#pragma once
#include "pcie_test.hpp"
#include "../drivers/pcie/root_port.hpp"

namespace flightos::tests::pcie_root_checks {
using namespace flightos::pcie;
using namespace flightos::pcie::s32g3;

struct SimulatedPort {
    PreparedPort binding{controller0,0,1,2,4,0x5fffffe000ULL,4096,true};
    pcie_checks::Mock config{};
    u32 ctrl1{0x100}, ctrl3{}, debug{}, atu_registers[9]{};
    usize acquisitions{}, releases{}, writes{}, aperture_reads{}, pauses{};
    bool held{}, deny_lock{}, illegal{}, ignore_enable{}, stuck_enabled{}, fail_disable{},
        disappear_on_aperture{}, fault_on_aperture{}, inject_write_error{}, ignore_write{};
    u64 error_address{};
    u64 atu_address(u32 offset) const noexcept {
        return binding.resources.atu.base+binding.outbound_region*atu_stride+offset;
    }
    void reset() noexcept {
        *this = {};
        config.reset();
        config.root[0x18/4] = 0xa5000000; // firmware has not assigned buses
    }
    static bool acquire(void* p) noexcept {
        auto& s=*static_cast<SimulatedPort*>(p);
        if (s.deny_lock || s.held) return false;
        ++s.acquisitions; s.held=true; return true;
    }
    static void release(void* p) noexcept {
        auto& s=*static_cast<SimulatedPort*>(p);
        if (!s.held) s.illegal=true;
        s.held=false; ++s.releases;
    }
    static ReadResult read(void* p,u64 address) noexcept {
        auto& s=*static_cast<SimulatedPort*>(p);
        if (!s.held) { s.illegal=true; return {ReadStatus::fault,0}; }
        const auto& r=s.binding.resources;
        if (address==r.control.base+general_control1) return {ReadStatus::ok,s.ctrl1};
        if (address==r.control.base+general_control3) return {ReadStatus::ok,s.ctrl3};
        if (address==r.dbi.base+port_debug1) return {ReadStatus::ok,s.debug};
        if (address>=s.atu_address(0) && address<=s.atu_address(atu_limit_hi) && !(address&3))
            return {ReadStatus::ok,s.atu_registers[(address-s.atu_address(0))/4]};
        if (address>=r.dbi.base && address<r.dbi.base+256)
            return pcie_checks::Mock::read(&s.config,{0,0,0},static_cast<u16>(address-r.dbi.base));
        if (address>=r.config.base && address<r.config.base+4096) {
            ++s.aperture_reads;
            const auto& a=s.atu_registers;
            const u64 base=(static_cast<u64>(a[atu_base_hi/4])<<32)|a[atu_base_lo/4];
            const u64 limit=(static_cast<u64>(a[atu_limit_hi/4])<<32)|a[atu_limit_lo/4];
            if (!(a[atu_ctrl2/4]&atu_enable) || a[atu_ctrl1/4]!=cfg0_tlp_type ||
                base!=s.binding.parent_config_base || limit!=base+s.binding.region_alignment-1 ||
                a[atu_target_hi/4] || (a[atu_target_lo/4]&0xffffU) ||
                (s.debug&(link_up|in_training))!=link_up) {
                s.illegal=true; return {ReadStatus::fault,0};
            }
            if (s.disappear_on_aperture) s.debug=0;
            if (s.fault_on_aperture) return {ReadStatus::fault,0};
            const u32 target=a[atu_target_lo/4];
            const Bdf bdf{static_cast<u8>(target>>24),static_cast<u8>((target>>19)&31),
                static_cast<u8>((target>>16)&7)};
            return pcie_checks::Mock::read(&s.config,bdf,static_cast<u16>(address-r.config.base));
        }
        s.illegal=true; return {ReadStatus::fault,0};
    }
    static bool write(void* p,u64 address,u32 value) noexcept {
        auto& s=*static_cast<SimulatedPort*>(p);
        if (!s.held) { s.illegal=true; return false; }
        ++s.writes;
        if (s.inject_write_error && address==s.error_address) return false;
        if (s.ignore_write && address==s.error_address) return true;
        const auto& r=s.binding.resources;
        if (address==r.control.base+general_control1) { s.ctrl1=value; return true; }
        if (address==r.control.base+general_control3) { s.ctrl3=value; return true; }
        if (address==r.dbi.base+0x18) { s.config.root[6]=value; return true; }
        if (address>=s.atu_address(0) && address<=s.atu_address(atu_limit_hi) && !(address&3)) {
            auto& reg=s.atu_registers[(address-s.atu_address(0))/4];
            if (address==s.atu_address(atu_ctrl2)) {
                if (value & atu_enable) {
                    if (s.ignore_enable) return true;
                } else if (reg & atu_enable) {
                    if (s.fail_disable) return false;
                    if (s.stuck_enabled) return true;
                }
            } else if (s.atu_registers[atu_ctrl2/4]&atu_enable) {
                s.illegal=true; return false;
            }
            reg=value; return true;
        }
        s.illegal=true; return false;
    }
    static bool wait(void* p,u32 delay) noexcept {
        auto& s=*static_cast<SimulatedPort*>(p);
        if (!s.held || delay!=9000) { s.illegal=true; return false; }
        ++s.pauses; return true;
    }
    RegisterIo io() noexcept { return {this,acquire,release,read,write,wait}; }
    bool clean() const noexcept {
        return !illegal && !held && acquisitions==releases;
    }
};
inline bool make_ready(SimulatedPort& simulated,RootPortSession& session) noexcept {
    if (!session.begin(10) || session.phase()!=PortPhase::training ||
        simulated.ctrl1!=0x104 || simulated.ctrl3!=1 || simulated.config.root[6]!=0xa5010100)
        return false;
    if (session.reader().read({1,0,0},0).status!=ReadStatus::link_down ||
        simulated.aperture_reads || !session.poll(11)) return false;
    simulated.debug=link_up|in_training;
    if (!session.poll(20) || session.phase()!=PortPhase::training) return false;
    simulated.debug=link_up;
    if (!session.poll(30) || session.phase()!=PortPhase::settling ||
        !session.poll(129) || session.phase()!=PortPhase::settling ||
        !session.poll(130) || session.phase()!=PortPhase::ready) return false;
    return true;
}
inline bool success_path() noexcept {
    SimulatedPort s{}; s.reset();
    // Make the parent-bus address distinct from the CPU aperture.
    s.binding.parent_config_base=0x1ffffe000ULL;
    RootPortSession session(s.io(),s.binding);
    if (!make_ready(s,session)) return false;
    auto reader=session.reader();
    const usize before=s.writes;
    if (reader.read({1,1,0},0).status!=ReadStatus::invalid_argument || s.writes!=before)
        return false;
    s.deny_lock=true;
    if (reader.read({1,0,0},0).status!=ReadStatus::retry || s.writes!=before) return false;
    s.deny_lock=false;
    Inventory inventory{};
    if (discover_direct(reader,0,inventory)!=ProbeStatus::ok || inventory.count!=1 ||
        inventory.functions[0].id.vendor!=0x1234 || s.aperture_reads==0 ||
        s.atu_registers[atu_ctrl2/4] || s.atu_registers[atu_target_lo/4]!=0x01000000 ||
        !s.clean()) return false;
    if (reader.read({1,0,3},0).status!=ReadStatus::absent ||
        s.atu_registers[atu_ctrl2/4] || s.atu_registers[atu_target_lo/4]!=0x01030000)
        return false;
    return session.stop() && session.phase()==PortPhase::failed &&
        session.fault()==PortFault::cancelled && !s.ctrl3 && s.clean() &&
        !session.begin(200);
}
inline bool training_failures() noexcept {
    SimulatedPort s{}; s.reset();
    { RootPortSession x(s.io(),s.binding);
      if (!x.begin(0,200) || !x.poll(199) || x.poll(200) ||
          x.fault()!=PortFault::training_timeout || s.ctrl3 || !s.clean()) return false; }
    s.reset();
    { RootPortSession x(s.io(),s.binding);
      if (!x.begin(10) || x.poll(9) || x.fault()!=PortFault::clock_regression || s.ctrl3)
          return false; }
    s.reset(); s.ctrl3=1;
    { RootPortSession x(s.io(),s.binding);
      if (x.begin(0) || x.fault()!=PortFault::not_quiescent || s.writes || !s.clean()) return false; }
    s.reset(); s.binding.outbound_count=2;
    { RootPortSession x(s.io(),s.binding);
      if (x.begin(0) || x.fault()!=PortFault::invalid_binding || s.writes) return false; }
    s.reset(); s.binding.parent_config_base=0x1001;
    { RootPortSession x(s.io(),s.binding);
      if (x.begin(0) || x.fault()!=PortFault::invalid_binding || s.writes) return false; }
    s.reset();
    { RootPortSession x(s.io(),s.binding);
      if (!x.begin(0)) return false;
      s.debug=link_up;
      if (!x.poll(10) || x.phase()!=PortPhase::settling) return false;
      s.debug=0;
      if (!x.poll(109) || x.phase()!=PortPhase::training) return false;
      s.debug=link_up;
      if (!x.poll(110) || !x.poll(209) || x.phase()!=PortPhase::settling ||
          !x.poll(210) || x.phase()!=PortPhase::ready) return false;
      s.debug=0;
      if (x.poll(211) || x.fault()!=PortFault::link_lost || s.ctrl3) return false; }
    return true;
}
inline bool transaction_failures() noexcept {
    SimulatedPort s{}; s.reset();
    { RootPortSession x(s.io(),s.binding);
      if (!make_ready(s,x)) return false;
      s.ignore_enable=true;
      if (x.reader().read({1,0,0},0).status!=ReadStatus::fault ||
          x.fault()!=PortFault::atu_timeout || x.phase()!=PortPhase::failed ||
          s.aperture_reads || s.pauses!=4 || s.ctrl3 || !s.clean()) return false; }
    s.reset();
    { RootPortSession x(s.io(),s.binding);
      if (!make_ready(s,x)) return false;
      s.stuck_enabled=true;
      if (x.reader().read({1,0,0},0).status!=ReadStatus::fault ||
          x.phase()!=PortPhase::quarantined || s.aperture_reads!=1 || s.pauses!=4 ||
          s.ctrl3 || !s.clean() || x.reader().read({1,0,0},0).status!=ReadStatus::link_down)
          return false; }
    s.reset();
    { RootPortSession x(s.io(),s.binding);
      if (!make_ready(s,x)) return false;
      s.disappear_on_aperture=true;
      if (x.reader().read({1,0,0},0).status!=ReadStatus::link_down ||
          x.fault()!=PortFault::link_lost || s.atu_registers[atu_ctrl2/4] || !s.clean()) return false; }
    s.reset();
    { RootPortSession x(s.io(),s.binding);
      if (!make_ready(s,x)) return false;
      s.fault_on_aperture=true;
      if (x.reader().read({1,0,0},0).status!=ReadStatus::fault ||
          x.fault()!=PortFault::configuration_io || s.atu_registers[atu_ctrl2/4] || !s.clean())
          return false; }
    s.reset();
    { RootPortSession x(s.io(),s.binding);
      if (!make_ready(s,x)) return false;
      s.atu_registers[atu_ctrl2/4]=atu_enable;
      if (x.reader().read({1,0,0},0).status!=ReadStatus::fault ||
          x.fault()!=PortFault::atu_not_owned || x.phase()!=PortPhase::quarantined ||
          s.aperture_reads || !(s.atu_registers[atu_ctrl2/4]&atu_enable) || !s.clean()) return false; }
    s.reset();
    { RootPortSession x(s.io(),s.binding);
      if (!make_ready(s,x)) return false;
      s.inject_write_error=true; s.error_address=s.atu_address(atu_target_lo);
      if (x.reader().read({1,0,0},0).status!=ReadStatus::fault ||
          x.phase()!=PortPhase::failed || s.aperture_reads || !s.clean()) return false; }
    s.reset();
    { RootPortSession x(s.io(),s.binding);
      if (!make_ready(s,x)) return false;
      s.ignore_write=true; s.error_address=s.atu_address(atu_target_lo);
      if (x.reader().read({1,0,0},0).status!=ReadStatus::fault ||
          x.phase()!=PortPhase::failed || s.aperture_reads || !s.clean()) return false; }
    return true;
}
inline bool run() noexcept { return success_path() && training_failures() && transaction_failures(); }
}
