#pragma once
#include "types.hpp"

namespace flightos::pcie {
using foundation::u8;
using foundation::u16;
using foundation::u32;
using foundation::u64;
using foundation::usize;

struct Bdf {
    u8 bus{}, device{}, function{};
    constexpr bool valid() const noexcept { return device < 32 && function < 8; }
};
enum class ReadStatus : u8 { ok, absent, retry, link_down, fault, invalid_argument };
struct ReadResult {
    ReadStatus status{ReadStatus::fault};
    u32 value{};
};

// A platform implementation must serialize each entire configuration transaction,
// translate bus errors safely, and check link state. No raw pointer access here.
struct ConfigReader {
    void* context{};
    ReadResult (*read_dword)(void*, Bdf, u16) noexcept{};
    ReadResult read(Bdf bdf, u16 offset) const noexcept {
        if (!read_dword || !bdf.valid() || offset > 4092 || (offset & 3U))
            return {ReadStatus::invalid_argument, 0};
        return read_dword(context, bdf, offset);
    }
};
constexpr u16 low16(u32 value) noexcept { return static_cast<u16>(value); }
constexpr u16 high16(u32 value) noexcept { return static_cast<u16>(value >> 16); }

struct Identity {
    u16 vendor{}, device{}, subsystem_vendor{}, subsystem_device{};
};
enum class BarKind : u8 { memory32, memory64, io, continuation };
struct Bar {
    BarKind kind{BarKind::memory32};
    bool prefetchable{};
    u64 address{};
    u32 raw_low{}, raw_high{};
};
// Zero is ambiguous: an implemented but unassigned memory BAR and an
// unimplemented BAR can both read zero. Read-only enumeration cannot size it.
constexpr bool decode_bars(const u32 (&words)[6], Bar (&out)[6]) noexcept {
    for (auto& bar : out) bar = {};
    Bar candidate[6]{};
    for (usize i = 0; i < 6; ++i) {
        const u32 word = words[i];
        auto& bar = candidate[i];
        bar.raw_low = word;
        if (word & 1U) {
            if (word & 2U) return false;
            bar.kind = BarKind::io;
            bar.address = word & ~3U;
        } else {
            bar.prefetchable = (word & 8U) != 0;
            const u32 type = (word >> 1) & 3U;
            if (type == 0) {
                bar.address = word & ~0xfU;
            } else if (type == 2 && i < 5) {
                bar.kind = BarKind::memory64;
                bar.raw_high = words[i + 1];
                bar.address = (static_cast<u64>(bar.raw_high) << 32) | (word & ~0xfU);
                candidate[++i].kind = BarKind::continuation;
            } else {
                return false; // reserved/legacy below-1MiB type or truncated pair
            }
        }
    }
    for (usize i = 0; i < 6; ++i) out[i] = candidate[i];
    return true;
}

struct Capabilities {
    u8 pcie_offset{}, msi_offset{}, msix_offset{};
    u8 pcie_version{}, port_type{}, max_speed{}, max_width{}, speed{}, width{};
    bool link_training{}, dll_active{}, dll_reporting{};
    u8 msi_max_vectors{};
    bool msi_64{}, msi_enabled{}, msix_enabled{};
    u16 msix_vectors{};
    u8 msix_table_bar{}, msix_pba_bar{};
    u32 msix_table_offset{}, msix_pba_offset{};
};
struct Function {
    Bdf bdf{};
    Identity id{};
    u8 revision{}, class_code{}, subclass{}, programming_interface{};
    bool multifunction{};
    u16 command{};
    Bar bars[6]{};
    Capabilities capabilities{};
};
enum class ProbeStatus : u8 { ok, absent, retry, link_down, io_error, malformed, unsupported };
constexpr ProbeStatus translate(ReadStatus status) noexcept {
    switch (status) {
    case ReadStatus::ok: return ProbeStatus::ok;
    case ReadStatus::absent: return ProbeStatus::absent;
    case ReadStatus::retry: return ProbeStatus::retry;
    case ReadStatus::link_down: return ProbeStatus::link_down;
    default: return ProbeStatus::io_error;
    }
}
inline ProbeStatus read_word(const ConfigReader& reader, Bdf bdf, u16 offset, u32& word) noexcept {
    const auto r = reader.read(bdf, offset);
    word = r.value;
    // Once identity has been read, disappearance is a failed snapshot. Raw
    // all-ones BAR values can be legitimate; the platform must distinguish
    // successful transactions from bus faults.
    return r.status == ReadStatus::absent ? ProbeStatus::link_down : translate(r.status);
}
inline ProbeStatus read_identity(const ConfigReader& reader, Bdf bdf, u32& word) noexcept {
    const auto r = reader.read(bdf, 0);
    word = r.value;
    if (r.status != ReadStatus::ok) return translate(r.status);
    if (low16(word) == 0xffff) return ProbeStatus::absent;
    if (word == 0xffff0001U) return ProbeStatus::retry; // Configuration Request Retry Status
    if (low16(word) == 0) return ProbeStatus::malformed;
    return ProbeStatus::ok;
}

constexpr bool valid_cap_offset(u8 offset) noexcept {
    return offset >= 0x40 && offset <= 0xfc && (offset & 3U) == 0;
}
inline ProbeStatus read_capabilities(const ConfigReader& reader, Bdf bdf,
                                     u8 next, Capabilities& out) noexcept {
    out = {};
    Capabilities c{};
    u64 visited{}, occupied{};
    while (next) {
        if (!valid_cap_offset(next)) return ProbeStatus::malformed;
        const u64 bit = 1ULL << (next / 4);
        if ((visited | occupied) & bit) return ProbeStatus::malformed;
        visited |= bit;
        u32 header{};
        auto status = read_word(reader, bdf, next, header);
        if (status != ProbeStatus::ok) return status;
        if (header == UINT32_MAX) return ProbeStatus::malformed;
        const u8 id = static_cast<u8>(header), following = static_cast<u8>(header >> 8);
        const u16 control = high16(header);
        usize extent = 4;
        switch (id) {
        case 0x10: { // PCI Express
            if (c.pcie_offset || next > 0xec) return ProbeStatus::malformed;
            extent = 20; // minimum link-register subset read here
            c.pcie_offset = next;
            c.pcie_version = static_cast<u8>(control & 0xfU);
            c.port_type = static_cast<u8>((control >> 4) & 0xfU);
            u32 link_cap{}, link_control_status{};
            status = read_word(reader, bdf, next + 0x0c, link_cap);
            if (status != ProbeStatus::ok) return status;
            status = read_word(reader, bdf, next + 0x10, link_control_status);
            if (status != ProbeStatus::ok) return status;
            if (!c.pcie_version || link_cap == UINT32_MAX || link_control_status == UINT32_MAX)
                return ProbeStatus::malformed;
            const u16 link_status = high16(link_control_status);
            c.max_speed = static_cast<u8>(link_cap & 0xfU);
            c.max_width = static_cast<u8>((link_cap >> 4) & 0x3fU);
            c.speed = static_cast<u8>(link_status & 0xfU);
            c.width = static_cast<u8>((link_status >> 4) & 0x3fU);
            c.link_training = (link_status & (1U << 11)) != 0;
            c.dll_active = (link_status & (1U << 13)) != 0;
            c.dll_reporting = (link_cap & (1U << 20)) != 0;
            break;
        }
        case 0x05: { // MSI, report only; do not program messages
            const u8 mmc = static_cast<u8>((control >> 1) & 7U);
            const bool wide = (control & 0x80U) != 0;
            const bool maskable = (control & 0x100U) != 0;
            const usize bytes = (wide ? 16U : 12U) + (maskable ? 8U : 0U);
            if (c.msi_offset || mmc > 5 || static_cast<usize>(next) + bytes > 256)
                return ProbeStatus::malformed;
            extent = bytes;
            c.msi_offset = next; c.msi_max_vectors = static_cast<u8>(1U << mmc);
            c.msi_64 = wide; c.msi_enabled = (control & 1U) != 0;
            break;
        }
        case 0x11: { // MSI-X, report BAR-relative table and pending bits
            if (c.msix_offset || next > 0xf4) return ProbeStatus::malformed;
            u32 table{}, pba{};
            status = read_word(reader, bdf, next + 4, table);
            if (status != ProbeStatus::ok) return status;
            status = read_word(reader, bdf, next + 8, pba);
            if (status != ProbeStatus::ok) return status;
            extent = 12;
            c.msix_table_bar = static_cast<u8>(table & 7U);
            c.msix_pba_bar = static_cast<u8>(pba & 7U);
            if (c.msix_table_bar > 5 || c.msix_pba_bar > 5) return ProbeStatus::malformed;
            c.msix_offset = next; c.msix_vectors = static_cast<u16>((control & 0x7ffU) + 1U);
            c.msix_enabled = (control & 0x8000U) != 0;
            c.msix_table_offset = table & ~7U; c.msix_pba_offset = pba & ~7U;
            break;
        }
        default: break;
        }
        for (usize offset = static_cast<usize>(next) + 4; offset < next + extent; offset += 4) {
            const u64 body_bit = 1ULL << (offset / 4);
            if ((visited | occupied) & body_bit) return ProbeStatus::malformed;
            occupied |= body_bit;
        }
        next = following;
    }
    out = c;
    return ProbeStatus::ok;
}

// Inspect a conventional type-0 PCIe endpoint function without writing BARs,
// command/status, interrupt registers, or endpoint memory.
inline ProbeStatus inspect_endpoint(const ConfigReader& reader, Bdf bdf, Function& out) noexcept {
    out = Function{};
    Function f{}; f.bdf = bdf;
    u32 id{}, cmd{}, cls{}, hdr{}, subs{}, cap{};
    auto status = read_identity(reader, bdf, id);
    if (status != ProbeStatus::ok) return status;
    auto get = [&](u16 offset, u32& word) noexcept {
        return read_word(reader, bdf, offset, word);
    };
    if ((status = get(4,cmd)) != ProbeStatus::ok ||
        (status = get(8,cls)) != ProbeStatus::ok ||
        (status = get(12,hdr)) != ProbeStatus::ok ||
        (status = get(0x2c,subs)) != ProbeStatus::ok) return status;
    if (cmd == UINT32_MAX || cls == UINT32_MAX || hdr == UINT32_MAX) return ProbeStatus::malformed;
    const u8 header = static_cast<u8>(hdr >> 16);
    if (header & 0x7fU) return ProbeStatus::unsupported;
    f.multifunction = (header & 0x80U) != 0;
    f.id = {low16(id),high16(id),low16(subs),high16(subs)};
    f.command = low16(cmd);
    f.revision = static_cast<u8>(cls);
    f.programming_interface = static_cast<u8>(cls >> 8);
    f.subclass = static_cast<u8>(cls >> 16);
    f.class_code = static_cast<u8>(cls >> 24);
    u32 words[6]{};
    for (u16 i = 0; i < 6; ++i)
        if ((status = get(static_cast<u16>(0x10 + 4 * i),words[i])) != ProbeStatus::ok) return status;
    if (!decode_bars(words,f.bars)) return ProbeStatus::malformed;
    if (cmd & (1U << 20)) {
        if ((status = get(0x34,cap)) != ProbeStatus::ok) return status;
        if (!static_cast<u8>(cap)) return ProbeStatus::malformed;
        status = read_capabilities(reader,bdf,static_cast<u8>(cap),f.capabilities);
        if (status != ProbeStatus::ok) return status;
    }
    const auto& c = f.capabilities;
    if (!c.pcie_offset || c.port_type > 1) return ProbeStatus::unsupported;
    if (c.link_training) return ProbeStatus::retry;
    if (!c.speed || !c.width || (c.dll_reporting && !c.dll_active)) return ProbeStatus::link_down;
    if (c.speed > c.max_speed || c.width > c.max_width) return ProbeStatus::malformed;
    if (c.msix_offset) {
        const auto table_kind = f.bars[c.msix_table_bar].kind;
        const auto pba_kind = f.bars[c.msix_pba_bar].kind;
        if (table_kind == BarKind::io || table_kind == BarKind::continuation ||
            pba_kind == BarKind::io || pba_kind == BarKind::continuation) return ProbeStatus::malformed;
    }
    // Detect disappearance or identity replacement while reading the snapshot.
    u32 last{};
    if ((status = read_identity(reader,bdf,last)) != ProbeStatus::ok)
        return status == ProbeStatus::absent ? ProbeStatus::link_down : status;
    if (id != last) return ProbeStatus::retry;
    out = f;
    return ProbeStatus::ok;
}
}
