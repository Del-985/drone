#pragma once
#include "../drivers/telit/telemetry_adapter.hpp"

namespace flightos::tests::fn990_checks {
using namespace drivers::telit;

static_assert(composition_id(UsbComposition::rndis) == 0x1072);
static_assert(composition_id(UsbComposition::rmnet) == 0x1070);
static_assert(composition_id(UsbComposition::mbim) == 0x1071);
static_assert(composition_id(UsbComposition::ecm) == 0x1073);

template<usize N, usize M>
inline bool transact(Probe& p, const char (&command)[N], const char (&response)[M], u64 now) noexcept {
    const auto request = p.take_command(now);
    if (!request.ok() || !foundation::equal(request.value, literal(command)) ||
        p.take_command(now).ok()) return false;
    // Feed a response one byte at a time. USB transfer boundaries need not align.
    for (usize i=0; i<M-1; ++i) p.receive({response+i,1},now+1);
    return true;
}

inline bool run() noexcept {
    Probe p{};
    live::Store store{};
    if (publish_firmware(p,store,0) != Status::invalid_argument ||
        p.take_command(0).ok() || p.attach(10) != Status::ok ||
        p.attach(10) != Status::invalid_argument) return false;
    if (!transact(p,"AT\r","AT\r\r\nOK\r\n",11) ||
        !transact(p,"AT+CGMM\r","\r\nFN990A40\r\nOK\r\n",13) ||
        !transact(p,"AT+CGMR\r","\r\n+UNRELATED: 4\r\n45.00.012\r\nOK\r\n",15) ||
        !transact(p,"AT#USBCFG?\r","\r\n#USBCFG: 2\r\nOK\r\n",17) ||
        !transact(p,"AT+CPIN?\r","\r\n+CPIN: READY\r\nOK\r\n",19) ||
        !transact(p,"AT+CEREG?\r","\r\n+CEREG: 2\r\n+CEREG: 1,\"0001\",\"abcd\",7\r\n+CEREG: 2,1,\"0001\",\"abcd\",7\r\nOK\r\n",21) ||
        !transact(p,"AT+C5GREG?\r","\r\n+C5GREG: 0,5\r\nOK\r\n",23)) return false;
    const auto& r = p.report();
    if (p.phase() != Phase::complete || r.model.validity != Validity::valid ||
        r.firmware.validity != Validity::valid || r.usb.value != UsbComposition::mbim ||
        r.sim.value != SimState::ready || r.eps.value != Registration::home ||
        r.fivegs.value != Registration::roaming || p.take_command(25).ok()) return false;
    if (publish_firmware(p,store,100) != Status::ok) return false;
    const auto sample = store.sample(offline::Id::modem_firmware_version);
    if (!sample.ok() || sample.value.validity != Validity::valid ||
        sample.value.value.length != 9 || sample.value.timestamp != 100 ||
        store.sample(offline::Id::modem_serial_number).value.validity != Validity::unavailable) return false;

    p.detach();
    if (p.phase() != Phase::detached || p.report().firmware.validity != Validity::unavailable ||
        p.attach(0,10) != Status::ok || !p.take_command(1).ok()) return false;
    p.poll(10);
    if (p.phase() != Phase::awaiting) return false;
    p.poll(11);
    p.receive(literal("OK\r\n"),12);
    if (p.phase() != Phase::failed || p.failure() != Failure::timeout || p.take_command(13).ok()) return false;

    p.detach();
    if (p.attach(0) != Status::ok || !transact(p,"AT\r","OK\r\n",1) ||
        !transact(p,"AT+CGMM\r","FN990A28\r\nOK\r\n",3) ||
        p.failure() != Failure::wrong_model || p.report().model.validity == Validity::valid) return false;

    p.detach();
    if (p.attach(0) != Status::ok || !transact(p,"AT\r","OK\r\n",1) ||
        !transact(p,"AT+CGMM\r","FN990A40\r\nOK\r\n",3) ||
        !transact(p,"AT+CGMR\r","45.00.012\r\nOK\r\n",5) ||
        !transact(p,"AT#USBCFG?\r","1\r\nOK\r\n",7) ||
        !transact(p,"AT+CPIN?\r","+CPIN: SIM PIN\r\nOK\r\n",9) ||
        !transact(p,"AT+CEREG?\r","+CEREG: 0,99\r\nOK\r\n",11) ||
        !transact(p,"AT+C5GREG?\r","+CME ERROR: 4\r\n",13)) return false;
    if (p.phase() != Phase::complete || p.report().usb.value != UsbComposition::rmnet ||
        p.report().sim.value != SimState::pin_required || p.report().eps.validity != Validity::invalid ||
        p.report().fivegs.validity != Validity::invalid) return false;

    // An unsolicited line split around a command boundary must stay one line,
    // whether its second half arrives before or after the next command.
    constexpr bool arrival_orders[] = {true, false};
    for (const bool before : arrival_orders) {
        p.detach();
        if (p.attach(0) != Status::ok || !p.take_command(1).ok()) return false;
        p.receive(literal("OK\r\n+CER"),2);
        if (before) p.receive(literal("EG: 1\r\n"),2);
        if (!p.take_command(3).ok()) return false;
        if (!before) p.receive(literal("EG: 1\r\n"),4);
        p.receive(literal("FN990A40\r\nOK\r\n"),4);
        if (p.phase() != Phase::ready || p.report().model.validity != Validity::valid) return false;
    }

    // A line beginning between commands must never satisfy the next command,
    // even if its completed contents look like a terminal result or identity.
    constexpr TextView idle_lines[] = {literal("+CEREG: 1"), literal("OK"),
                                      literal("ERROR"), literal("IDLE NOTICE")};
    for (const auto idle : idle_lines) {
        for (usize split=1; split<=idle.size; ++split) {
            for (const bool before : arrival_orders) {
                p.detach();
                if (p.attach(0) != Status::ok || !p.take_command(1).ok()) return false;
                p.receive(literal("OK\r\n"),2);
                p.receive({idle.data, split},2);
                if (before) {
                    p.receive({idle.data+split, idle.size-split},2);
                    p.receive(literal("\r\n"),2);
                }
                const auto req = p.take_command(3);
                if (!req.ok() || !foundation::equal(req.value,literal("AT+CGMM\r"))) return false;
                if (!before) {
                    p.receive({idle.data+split, idle.size-split},4);
                    p.receive(literal("\r\n"),4);
                }
                if (p.phase() != Phase::awaiting || p.report().model.validity != Validity::unavailable)
                    return false;
                p.receive(literal("FN990A40\r\nOK\r\n"),4);
                if (p.phase() != Phase::ready || p.report().model.validity != Validity::valid)
                    return false;
            }
        }
    }

    // The selected firmware reference documents only modes 0–2 for both
    // read queries. Reject undocumented mode values without changing modem state.
    p.detach();
    if (p.attach(0) != Status::ok || !transact(p,"AT\r","OK\r\n",1) ||
        !transact(p,"AT+CGMM\r","FN990A40\r\nOK\r\n",3) ||
        !transact(p,"AT+CGMR\r","45.00.012\r\nOK\r\n",5) ||
        !transact(p,"AT#USBCFG?\r","1\r\nOK\r\n",7) ||
        !transact(p,"AT+CPIN?\r","+CPIN: READY\r\nOK\r\n",9) ||
        !transact(p,"AT+CEREG?\r","+CEREG: 3,1\r\nOK\r\n",11) ||
        !transact(p,"AT+C5GREG?\r","+C5GREG: 5,1\r\nOK\r\n",13) ||
        p.phase() != Phase::complete || p.report().eps.validity != Validity::invalid ||
        p.report().fivegs.validity != Validity::invalid) return false;

    p.detach();
    if (p.attach(10) != Status::ok || !p.take_command(11).ok()) return false;
    p.poll(10);
    if (p.failure() != Failure::clock) return false;
    p.detach();
    if (p.attach(1) != Status::ok || !p.take_command(2).ok()) return false;
    for (usize i=0; i<513; ++i) p.receive(literal("A"),3);
    if (p.failure() != Failure::malformed) return false;
    p.detach();
    if (p.attach(1) != Status::ok || !p.take_command(2).ok()) return false;
    p.transport_failed();
    return p.phase() == Phase::failed && p.failure() == Failure::transport;
}
}
