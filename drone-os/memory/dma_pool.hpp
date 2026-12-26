#pragma once
#include "types.hpp"

namespace flightos::memory::dma {
using foundation::u8;
using foundation::u16;
using foundation::u32;
using foundation::u64;
using foundation::usize;

enum class Direction : u8 { to_device, from_device, bidirectional };
enum class Owner : u8 { free, cpu, device, quarantined };
// Separate CPU and requester-visible addresses: no virtual-to-bus cast.
// Platform callbacks must enforce ordering and cache maintenance for the full
// cache-line-isolated span; even coherent mappings need ownership barriers.
struct Region {
    u64 cpu_base{}, bus_base{}, bytes{};
    u32 cache_line{};
};
struct SyncOps {
    void* context{};
    bool (*clear)(void*,u64,u64) noexcept{};
    bool (*for_device)(void*,u64,u64,Direction) noexcept{};
    bool (*for_cpu)(void*,u64,u64,Direction) noexcept{};
    // Must prove all outstanding DMA is drained or requester access revoked.
    bool (*quiesced)(void*) noexcept{};
};
struct Handle { u16 index{}; u64 generation{}; };
struct Buffer { Handle handle{}; u64 cpu_address{}, bus_address{}, bytes{}; };
constexpr bool power2(u64 n) noexcept { return n && !(n&(n-1)); }

// Fixed-size cache-line-exclusive slots for streaming DMA. Caller serializes
// all methods. This is bookkeeping, not an allocator of physical memory or
// IOMMU mappings. Ring/control structures shared concurrently require a
// separate coherent-memory contract.
template<usize Slots> class Pool {
    static_assert(Slots>0 && Slots<=65535);
    struct Slot { Owner owner{}; u64 generation{}, used{}; Direction direction{}; };
    Region region_{};
    SyncOps ops_{};
    u64 stride_{};
    bool valid_{};
    Slot slots_[Slots]{};
    bool valid_handle(Handle h) const noexcept {
        return valid_ && h.index<Slots && h.generation && slots_[h.index].generation==h.generation;
    }
    u64 cpu(usize i) const noexcept { return region_.cpu_base+i*stride_; }
    u64 bus(usize i) const noexcept { return region_.bus_base+i*stride_; }
public:
    Pool(Region region,SyncOps ops,u64 stride,u64 address_limit=UINT64_MAX) noexcept :
        region_(region),ops_(ops),stride_(stride) {
        valid_=ops.clear && ops.for_device && ops.for_cpu && ops.quiesced &&
            power2(region.cache_line) && power2(stride) && stride>=region.cache_line &&
            region.cpu_base && !(region.cpu_base&(stride-1)) &&
            !(region.bus_base&(stride-1)) && stride<=UINT64_MAX/Slots &&
            region.bytes>=stride*Slots && region.cpu_base<=UINT64_MAX-(region.bytes-1) &&
            region.bus_base<=address_limit && region.bytes-1<=address_limit-region.bus_base;
    }
    Pool(const Pool&)=delete;
    Pool& operator=(const Pool&)=delete;
    bool valid() const noexcept { return valid_; }
    Owner owner(Handle h) const noexcept { return valid_handle(h)?slots_[h.index].owner:Owner::free; }
    bool allocate(u64 bytes,Buffer& out) noexcept {
        out={};
        if (!valid_ || !bytes || bytes>stride_) return false;
        for (usize i=0;i<Slots;++i) {
            auto& s=slots_[i];
            if (s.owner!=Owner::free || s.generation==UINT64_MAX) continue;
            ++s.generation; s.used=bytes;
            if (!ops_.clear(ops_.context,cpu(i),stride_)) { s.owner=Owner::quarantined; return false; }
            s.owner=Owner::cpu;
            out={{static_cast<u16>(i),s.generation},cpu(i),bus(i),bytes}; return true;
        }
        return false;
    }
    bool publish(Handle h,Direction direction) noexcept {
        if (!valid_handle(h) || slots_[h.index].owner!=Owner::cpu ||
            (direction!=Direction::to_device && direction!=Direction::from_device &&
             direction!=Direction::bidirectional)) return false;
        auto& s=slots_[h.index]; s.direction=direction;
        if (!ops_.for_device(ops_.context,cpu(h.index),stride_,direction)) {
            s.owner=Owner::quarantined; return false;
        }
        s.owner=Owner::device; return true;
    }
    // Call only on a verified completion for this exact generation. Transfer
    // length validation is separate from cache synchronization.
    bool complete(Handle h,u64 transferred) noexcept {
        if (!valid_handle(h) || slots_[h.index].owner!=Owner::device) return false;
        auto& s=slots_[h.index];
        if (transferred>s.used || !ops_.for_cpu(ops_.context,cpu(h.index),stride_,s.direction)) {
            s.owner=Owner::quarantined; return false;
        }
        s.owner=Owner::cpu; return true;
    }
    bool release(Handle h) noexcept {
        if (!valid_handle(h) || slots_[h.index].owner!=Owner::cpu) return false;
        slots_[h.index].owner=Owner::free; slots_[h.index].used=0; return true;
    }
    // A timeout is not a completion. Freeze any device-owned slots; do not
    // return their storage until the isolation/stop callback confirms safety.
    void quarantine_outstanding() noexcept {
        for (auto& s:slots_) if (s.owner==Owner::device) s.owner=Owner::quarantined;
    }
    bool reclaim_quarantined() noexcept {
        if (!valid_ || !ops_.quiesced(ops_.context)) return false;
        bool all=true;
        for (usize i=0;i<Slots;++i) {
            auto& s=slots_[i];
            if (s.owner!=Owner::quarantined) continue;
            if (!ops_.for_cpu(ops_.context,cpu(i),stride_,s.direction) ||
                !ops_.clear(ops_.context,cpu(i),stride_)) { all=false; continue; }
            s.owner=Owner::free; s.used=0;
        }
        return all;
    }
};
}
