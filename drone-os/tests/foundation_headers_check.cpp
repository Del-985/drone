#include "types.hpp"
#include "status.hpp"
#include "result.hpp"
#include "checked_math.hpp"
#include "fixed_array.hpp"
#include "text_view.hpp"
#include "version.hpp"

#include "diagnostic_record.hpp"
#include "diagnostic_summary.hpp"
#include "offline_review.hpp"
#include "telemetry_schema.hpp"
#include "offline_telemetry_dictionary.hpp"
#include "memory/region_map.hpp"
#include "memory/bump_allocator.hpp"
#include "memory/fixed_pool.hpp"
#include "drivers/qemu_virt_irq.hpp"
#include "scheduler/cooperative_scheduler.hpp"
#include "ipc/message_channel.hpp"
#include "services/service_registry.hpp"
#include "diagnostics/offline_recorder.hpp"

static_assert(foundation::major == 0 && foundation::minor == 2 && foundation::patch == 0);
static_assert(foundation::checked_add(1, 2).ok());
static_assert(foundation::checked_multiply(3, 7).value == 21);
static_assert(foundation::FixedArray<foundation::u32, 2>{}.size() == 2);
static_assert(foundation::equal({"ok", 2}, {"ok", 2}));
static_assert(flightos::memory::region_valid(
    {0x1000, 0x100, flightos::memory::RegionKind::ram, {"ram", 3}}));
static_assert(flightos::memory::region_map_valid(nullptr, 0));

inline void memory_headers_compile_check() noexcept {
    foundation::u8 storage[64];
    flightos::memory::BumpAllocator allocator(storage, sizeof(storage));
    const auto allocation = allocator.allocate(8, 8);
    (void)allocation;

    flightos::memory::FixedPool<64, 8> pool{};
    const auto block = pool.allocate();
    if (block.ok()) {
        (void)pool.deallocate(block.value);
    }
}
