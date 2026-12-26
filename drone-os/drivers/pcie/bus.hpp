#pragma once
#include "resources.hpp"

namespace flightos::pcie {
// All callbacks after acquire execute under a single exclusive port lease.
// A backend must contain failed bus transactions and bound completion time.
struct BusOps {
    void* context{};
    bool (*acquire)(void*) noexcept{};
    void (*release)(void*) noexcept{};
    ReadResult (*read)(void*,Bdf,u16) noexcept{};
    bool (*write)(void*,Bdf,u16,u32) noexcept{};
    bool (*map_memory)(void*,MemoryWindow) noexcept{};
    bool (*unmap_memory)(void*) noexcept{};
    ReadResult (*read_memory)(void*,u64) noexcept{};
    bool (*write_memory)(void*,u64,u32) noexcept{};
    constexpr bool valid() const noexcept {
        return acquire && release && read && write && map_memory && unmap_memory &&
            read_memory && write_memory;
    }
};
class BusLease {
    BusOps ops_{};
    bool held_{};
public:
    explicit BusLease(BusOps ops) noexcept : ops_(ops), held_(ops.valid() && ops.acquire(ops.context)) {}
    ~BusLease() { if (held_) ops_.release(ops_.context); }
    BusLease(const BusLease&)=delete;
    BusLease& operator=(const BusLease&)=delete;
    bool held() const noexcept { return held_; }
    ReadResult read(Bdf bdf,u16 off) const noexcept {
        if (!held_ || !bdf.valid() || off>4092 || (off&3U)) return {ReadStatus::invalid_argument,0};
        return ops_.read(ops_.context,bdf,off);
    }
    bool write(Bdf bdf,u16 off,u32 value) const noexcept {
        return held_ && bdf.valid() && off<=4092 && !(off&3U) && ops_.write(ops_.context,bdf,off,value);
    }
    bool write_verify(Bdf bdf,u16 off,u32 value,u32 mask=UINT32_MAX) const noexcept {
        if (!write(bdf,off,value)) return false;
        const auto check=read(bdf,off);
        return check.status==ReadStatus::ok && (check.value&mask)==(value&mask);
    }
    // PCI status in upper half is W1C. Never echo it back into a command write.
    bool command(Bdf bdf,u16 value) const noexcept { return write_verify(bdf,4,value,0xffff); }
    bool map(MemoryWindow w) const noexcept { return held_ && ops_.map_memory(ops_.context,w); }
    bool unmap() const noexcept { return held_ && ops_.unmap_memory(ops_.context); }
    ReadResult memory_read(u64 address) const noexcept {
        if (!held_ || (address&3U)) return {ReadStatus::invalid_argument,0};
        return ops_.read_memory(ops_.context,address);
    }
    bool memory_write(u64 address,u32 value) const noexcept {
        return held_ && !(address&3U) && ops_.write_memory(ops_.context,address,value);
    }
};
constexpr bool valid_window(MemoryWindow w) noexcept {
    return w.bytes && w.pci_base<=UINT64_MAX-(w.bytes-1) && w.cpu_base<=UINT64_MAX-(w.bytes-1);
}
constexpr bool memory_contains(MemoryWindow w,u64 address,u64 length) noexcept {
    return valid_window(w) && length && address>=w.cpu_base &&
        address-w.cpu_base<w.bytes && length<=w.bytes-(address-w.cpu_base);
}
}
