#pragma once
#include "../../include/offline_telemetry_dictionary.hpp"

namespace flightos::drivers::telit {
using foundation::u8;
using foundation::u16;
using foundation::u64;
using foundation::usize;
using foundation::TextView;
using foundation::Status;
using offline::Identifier;
using telemetry::Validity;

// FN990 AT Commands Reference Guide 80691ST11097A Rev.2.
// Read-only commissioning probe; transport supplies an already-open AT byte stream.
enum class Phase : u8 { detached, ready, awaiting, complete, failed };
enum class Failure : u8 { none, timeout, transport, malformed, wrong_model, modem_error, clock };
enum class Command : u8 { attention, model, revision, usb_configuration, sim, eps, fivegs };
enum class UsbComposition : u8 { rndis = 0, rmnet = 1, mbim = 2, ecm = 3 };
enum class SimState : u8 { unknown, ready, pin_required, puk_required, other_password };
enum class Registration : u8 {
    idle = 0, home = 1, searching = 2, denied = 3, unknown = 4, roaming = 5,
    sms_home = 6, sms_roaming = 7, emergency_only = 8, csfb_home = 9, csfb_roaming = 10
};

template<class T> struct Observation {
    T value{};
    Validity validity{Validity::unavailable};
};
struct Report {
    Observation<Identifier> model{};
    Observation<Identifier> firmware{};
    Observation<UsbComposition> usb{};
    Observation<SimState> sim{};
    Observation<Registration> eps{};
    Observation<Registration> fivegs{};
};

constexpr u16 composition_id(UsbComposition type) noexcept {
    switch (type) {
    case UsbComposition::rndis: return 0x1072;
    case UsbComposition::rmnet: return 0x1070;
    case UsbComposition::mbim: return 0x1071;
    case UsbComposition::ecm: return 0x1073;
    }
    return 0;
}

template<usize N> constexpr TextView literal(const char (&s)[N]) noexcept { return {s, N-1}; }
constexpr bool starts(TextView text, TextView prefix) noexcept {
    return text.valid() && prefix.valid() && text.size >= prefix.size &&
           foundation::equal({text.data, prefix.size}, prefix);
}
constexpr TextView trim(TextView text) noexcept {
    while (text.size && (text.data[0] == ' ' || text.data[0] == '\t')) {
        ++text.data; --text.size;
    }
    while (text.size && (text.data[text.size-1] == ' ' || text.data[text.size-1] == '\t')) --text.size;
    return text;
}
constexpr void skip_space(TextView& text) noexcept { text = trim(text); }

constexpr bool number(TextView& text, u8& out) noexcept {
    skip_space(text);
    if (!text.size || text.data[0] < '0' || text.data[0] > '9') return false;
    unsigned value = 0;
    while (text.size && text.data[0] >= '0' && text.data[0] <= '9') {
        value = value*10U + static_cast<unsigned>(text.data[0]-'0');
        if (value > 255) return false;
        ++text.data; --text.size;
    }
    out = static_cast<u8>(value);
    skip_space(text);
    return true;
}
constexpr bool comma(TextView& text) noexcept {
    if (!text.size || text.data[0] != ',') return false;
    ++text.data; --text.size;
    return true;
}
constexpr TextView body(TextView text, TextView prefix) noexcept {
    return trim({text.data + prefix.size, text.size - prefix.size});
}

constexpr TextView command_line(Command command) noexcept {
    switch (command) {
    case Command::attention: return literal("AT\r");
    case Command::model: return literal("AT+CGMM\r");
    case Command::revision: return literal("AT+CGMR\r");
    case Command::usb_configuration: return literal("AT#USBCFG?\r");
    case Command::sim: return literal("AT+CPIN?\r");
    case Command::eps: return literal("AT+CEREG?\r");
    case Command::fivegs: return literal("AT+C5GREG?\r");
    }
    return {};
}

class Probe {
    static constexpr usize line_capacity = 512;
    Phase phase_{Phase::detached};
    Failure failure_{Failure::none};
    Command command_{Command::attention};
    Report report_{};
    // Staged one-line response, committed only when terminal OK arrives.
    Observation<Identifier> identity_{};
    u8 numeric_{};
    bool saw_response_{};
    bool malformed_{};
    u64 last_time_{};
    u64 sent_at_{};
    u64 timeout_ms_{};
    char line_[line_capacity]{};
    usize used_{};
    bool idle_partial_{};

    constexpr void fail(Failure reason) noexcept {
        phase_ = Phase::failed;
        failure_ = reason;
        used_ = 0;
        idle_partial_ = false;
    }
    constexpr bool advance_clock(u64 now) noexcept {
        if (now < last_time_) { fail(Failure::clock); return false; }
        last_time_ = now;
        if (phase_ == Phase::awaiting && now-sent_at_ >= timeout_ms_) {
            fail(Failure::timeout);
            return false;
        }
        return phase_ == Phase::ready || phase_ == Phase::awaiting;
    }
    constexpr bool required() const noexcept {
        return command_ == Command::attention || command_ == Command::model ||
               command_ == Command::revision;
    }
    constexpr void advance() noexcept {
        if (command_ == Command::fivegs) phase_ = Phase::complete;
        else {
            command_ = static_cast<Command>(static_cast<u8>(command_)+1);
            phase_ = Phase::ready;
        }
    }
    constexpr void invalid_observation() noexcept {
        switch (command_) {
        case Command::usb_configuration: report_.usb.validity = Validity::invalid; break;
        case Command::sim: report_.sim.validity = Validity::invalid; break;
        case Command::eps: report_.eps.validity = Validity::invalid; break;
        case Command::fivegs: report_.fivegs.validity = Validity::invalid; break;
        default: break;
        }
    }
    constexpr void finish(bool ok) noexcept {
        if (!ok || malformed_ || (command_ != Command::attention && !saw_response_)) {
            if (required()) { fail(!ok ? Failure::modem_error : Failure::malformed); return; }
            invalid_observation();
            advance();
            return;
        }
        switch (command_) {
        case Command::attention: break;
        case Command::model:
            if (!foundation::equal({identity_.value.bytes, identity_.value.length}, literal("FN990A40"))) {
                fail(Failure::wrong_model); return;
            }
            report_.model = identity_;
            break;
        case Command::revision: report_.firmware = identity_; break;
        case Command::usb_configuration:
            report_.usb = {static_cast<UsbComposition>(numeric_), Validity::valid}; break;
        case Command::sim: report_.sim = {static_cast<SimState>(numeric_), Validity::valid}; break;
        case Command::eps: report_.eps = {static_cast<Registration>(numeric_), Validity::valid}; break;
        case Command::fivegs: report_.fivegs = {static_cast<Registration>(numeric_), Validity::valid}; break;
        }
        advance();
    }
    constexpr bool registration(TextView text, TextView prefix) noexcept {
        // Read response is mode,status. Short URCs have status only, and long
        // URCs have a quoted/empty TAC next. Ignore these without storing location data.
        if (!starts(text,prefix)) return false;
        auto tail = body(text,prefix);
        u8 mode{}, status{};
        if (!number(tail,mode) || !comma(tail)) return true;
        skip_space(tail);
        if (!tail.size || tail.data[0] == '"' || tail.data[0] == ',') return true;
        if (!number(tail,status) || mode > 2 || status > 10 ||
            (tail.size && tail.data[0] != ',')) { malformed_ = true; return true; }
        set_numeric(status);
        return true;
    }
    constexpr void set_numeric(u8 value) noexcept {
        if (saw_response_) malformed_ = true;
        else { numeric_ = value; saw_response_ = true; }
    }
    constexpr void process_line(TextView text) noexcept {
        text = trim(text);
        if (!text.size || phase_ != Phase::awaiting) return;
        const auto echo = command_line(command_);
        if (foundation::equal(text, {echo.data, echo.size-1})) return;
        if (foundation::equal(text,literal("OK"))) { finish(true); return; }
        if (foundation::equal(text,literal("ERROR")) || starts(text,literal("+CME ERROR:")) ||
            starts(text,literal("+CMS ERROR:"))) { finish(false); return; }

        if (command_ == Command::eps && registration(text,literal("+CEREG:"))) return;
        if (command_ == Command::fivegs && registration(text,literal("+C5GREG:"))) return;
        if (command_ == Command::sim && starts(text,literal("+CPIN:"))) {
            const auto code = body(text,literal("+CPIN:"));
            if (!code.size) { malformed_ = true; return; }
            SimState state = SimState::unknown;
            if (foundation::equal(code,literal("READY"))) state = SimState::ready;
            else if (foundation::equal(code,literal("SIM PIN"))) state = SimState::pin_required;
            else if (foundation::equal(code,literal("SIM PUK"))) state = SimState::puk_required;
            else if (foundation::equal(code,literal("SIM PIN2")) || foundation::equal(code,literal("SIM PUK2")) ||
                     foundation::equal(code,literal("PH-SIM PIN")) || foundation::equal(code,literal("PH-FSIM PIN")) ||
                     foundation::equal(code,literal("PH-FSIM PUK"))) state = SimState::other_password;
            else { malformed_ = true; return; }
            set_numeric(static_cast<u8>(state));
            return;
        }
        if (command_ == Command::usb_configuration && starts(text,literal("#USBCFG:"))) {
            auto tail = body(text,literal("#USBCFG:"));
            u8 mode{};
            if (!number(tail,mode) || tail.size || mode > 3) malformed_ = true;
            else set_numeric(mode);
            return;
        }
        // Ignore unrelated unsolicited notifications. A bare mode is also
        // accepted for #USBCFG? because the manual specifies the number only.
        if (text.data[0] == '+' || text.data[0] == '#' || foundation::equal(text,literal("RING")) ||
            foundation::equal(text,literal("RDY")) || foundation::equal(text,literal("NO CARRIER"))) return;
        if (command_ == Command::model || command_ == Command::revision) {
            const auto value = Identifier::from(text);
            if (saw_response_ || !value.ok()) malformed_ = true;
            else { identity_ = {value.value, Validity::valid}; saw_response_ = true; }
        } else if (command_ == Command::usb_configuration) {
            u8 mode{};
            if (!number(text,mode) || text.size || mode > 3) malformed_ = true;
            else set_numeric(mode);
        }
    }

public:
    // Call only after module activation and opening a fresh, drained AT stream.
    constexpr Status attach(u64 now_ms, u64 timeout_ms = 3000) noexcept {
        if (phase_ != Phase::detached || timeout_ms == 0) return Status::invalid_argument;
        last_time_ = now_ms;
        timeout_ms_ = timeout_ms;
        phase_ = Phase::ready;
        return Status::ok;
    }
    constexpr void detach() noexcept { *this = Probe{}; }
    constexpr void transport_failed() noexcept { fail(Failure::transport); }
    constexpr Phase phase() const noexcept { return phase_; }
    constexpr Failure failure() const noexcept { return failure_; }
    constexpr const Report& report() const noexcept { return report_; }

    // The transport must send this entire command exactly once. Failure after a
    // partial write requires transport_failed(), followed by reopening the stream.
    constexpr foundation::Result<TextView> take_command(u64 now_ms) noexcept {
        if (phase_ != Phase::ready || !advance_clock(now_ms))
            return {Status::out_of_range, {}};
        saw_response_ = false;
        malformed_ = false;
        identity_ = {};
        numeric_ = 0;
        // A line already in progress began while no command was outstanding.
        // Consume it through its delimiter, but never attribute it to the new command.
        idle_partial_ = used_ != 0;
        sent_at_ = now_ms;
        phase_ = Phase::awaiting;
        return {Status::ok, command_line(command_)};
    }

    constexpr void poll(u64 now_ms) noexcept {
        if (phase_ == Phase::ready || phase_ == Phase::awaiting) advance_clock(now_ms);
    }

    // Arbitrarily fragmented CR/LF-delimited verbose AT responses.
    constexpr void receive(TextView chunk, u64 now_ms) noexcept {
        // Also accept bytes between commands, so that lines stay whole.
        // process_line() ignores anything completed while nothing is outstanding.
        if (phase_ != Phase::ready && phase_ != Phase::awaiting) return;
        if (!advance_clock(now_ms)) return;
        if (!chunk.valid()) { fail(Failure::malformed); return; }
        for (usize i=0; i<chunk.size && (phase_ == Phase::ready || phase_ == Phase::awaiting); ++i) {
            const char c = chunk.data[i];
            if (c == '\r' || c == '\n') {
                if (!idle_partial_) process_line({line_, used_});
                used_ = 0;
                idle_partial_ = false;
            } else {
                if ((c < 32 && c != '\t') || c > 126 || used_ == line_capacity) {
                    fail(Failure::malformed);
                    break;
                }
                line_[used_++] = c;
            }
        }
    }
};
}
