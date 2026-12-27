#if FLIGHTOS_DIAGNOSTICS
#include "../tests/offline_frame_test.hpp"
#include "../tests/fn990a40_test.hpp"
#include "../tests/usb_host_test.hpp"
#include "../tests/pcie_test.hpp"
#include "../tests/pcie_root_port_test.hpp"
#include "../tests/pcie_endpoint_test.hpp"
#endif
#include "checked_math.hpp"
#include "version.hpp"
#include "drivers/pl011_uart.hpp"
#include "drivers/qemu_virt_irq.hpp"
#include "memory/bump_allocator.hpp"
#include "memory/fixed_pool.hpp"
#include "memory/region_map.hpp"
#include "scheduler/cooperative_scheduler.hpp"
#include "ipc/message_channel.hpp"
#include "services/service_registry.hpp"
#include "diagnostics/offline_recorder.hpp"
#include "telemetry/kernel_producers.hpp"

static_assert(foundation::major == 0 && foundation::minor == 2);
static_assert(foundation::checked_add(1, 2).ok());

extern "C" foundation::u8 _kernel_start[];
extern "C" foundation::u8 _kernel_end[];
extern "C" foundation::u8 _stack_bottom[];
extern "C" foundation::u8 _stack_top[];
extern "C" foundation::u8 _heap_start[];
extern "C" foundation::u8 _heap_end[];

extern "C" void flightos_install_vectors() noexcept;
extern "C" foundation::u64 flightos_exception_selftest() noexcept;
extern "C" foundation::u64 flightos_irq_register_selftest(
    const volatile foundation::u64*, foundation::u64, foundation::u64) noexcept;
extern "C" void flightos_enable_irq() noexcept;
extern "C" void flightos_disable_irq() noexcept;

extern "C" void flightos_irq_dispatch() noexcept {
    flightos::platform::qemu_virt::handle_irq();
}

namespace {
flightos::ipc::MessageChannel<16, 2> self_test_channel;
flightos::services::ServiceRegistry<2> self_test_registry;
foundation::u64 self_test_service_acc = 0;
flightos::diagnostics::OfflineRecorder<4> self_test_recorder;

flightos::live::Store live_store{};

bool telemetry_self_test() noexcept {
    using namespace flightos::offline;
    self_test_recorder.reset();
    const auto initial = live_store.sample(Id::self_test_passed);
    if (!initial.ok() || initial.value.validity != Validity::unavailable) return false;
    const auto result = self_test_recorder.record(1, 103, 42, pack(true), Validity::valid);
    flightos::ipc::MessageHeader header{};
    flightos::diagnostics::OfflineRecord record{};
    return result.ok() &&
        self_test_recorder.pop(header, record) == foundation::Status::ok &&
        record.field_id == 103 && record.value.type == Type::boolean &&
        record.value.length == 1 && record.value.bytes[0] == 1 &&
        self_test_recorder.count() == 0;
}

foundation::Status test_svc_cb(void* ctx, foundation::u32 op, foundation::u64 arg) noexcept {
    foundation::u64* acc = static_cast<foundation::u64*>(ctx);
    if (op == 1U && acc != nullptr) {
        *acc += arg;
        return foundation::Status::ok;
    }
    return foundation::Status::out_of_range;
}

bool ipc_self_test() noexcept {
    self_test_channel.reset();
    const foundation::u8 tx[4] = {0x11, 0x22, 0x33, 0x44};
    const auto seq = self_test_channel.send(1U, 7U, tx, 4U);
    if (!seq.ok() || seq.value != 1U || self_test_channel.count() != 1U) {
        return false;
    }
    flightos::ipc::MessageHeader hdr{};
    foundation::u8 rx[4]{};
    if (self_test_channel.receive(hdr, rx, 4U) != foundation::Status::ok) {
        return false;
    }
    return hdr.sender == 1U && hdr.tag == 7U && hdr.sequence == 1U && hdr.length == 4U &&
           rx[0] == 0x11 && rx[1] == 0x22 && rx[2] == 0x33 && rx[3] == 0x44 &&
           self_test_channel.count() == 0U;
}

bool service_self_test() noexcept {
    self_test_service_acc = 0;
    const auto id = self_test_registry.register_service({"sys", 3}, test_svc_cb, &self_test_service_acc);
    if (!id.ok()) {
        return false;
    }
    const auto found = self_test_registry.find_by_name({"sys", 3});
    if (!found.ok() || found.value != id.value) {
        return false;
    }
    if (self_test_registry.invoke(id.value, 1U, 99U) != foundation::Status::ok || self_test_service_acc != 99U) {
        return false;
    }
    return self_test_registry.stop_service(id.value) == foundation::Status::ok &&
           self_test_registry.active_count() == 0U;
}


void write_hex64(foundation::u64 v) noexcept {
    constexpr char hex[] = "0123456789abcdef";
    for (int shift = 60; shift >= 0; shift -= 4) {
        flightos::platform::qemu_virt::write_byte(hex[(v >> shift) & 0xFU]);
    }
}

}

extern "C" void flightos_exception_handler(
    foundation::u64 kind, foundation::u64 esr, foundation::u64 elr, foundation::u64 far) noexcept {
    using flightos::platform::qemu_virt::write_cstr;
    write_cstr("EXC: UNHANDLED\n");
    write_cstr("KIND: 0x");
    write_hex64(kind);
    write_cstr("\nESR: 0x");
    write_hex64(esr);
    write_cstr("\nELR: 0x");
    write_hex64(elr);
    write_cstr("\nFAR: 0x");
    write_hex64(far);
    write_cstr("\n");
    for (;;) {
        asm volatile("wfe");
    }
}

namespace {

constexpr char pl011_name[] = "QEMU virt PL011 UART0";
constexpr char kernel_name[] = "kernel image";
constexpr char stack_name[] = "kernel stack";
constexpr char heap_name[] = "kernel heap";

flightos::memory::MemoryRegion region_table[4]{};
flightos::scheduler::CooperativeScheduler<2> self_test_sched;

foundation::u64 address_of(const foundation::u8* symbol) noexcept {
    return static_cast<foundation::u64>(reinterpret_cast<uintptr_t>(symbol));
}

bool memory_self_test(flightos::memory::BumpAllocator& arena) noexcept {
    using flightos::memory::FixedPool;
    using flightos::memory::RegionKind;

    const foundation::u64 kernel_start = address_of(_kernel_start);
    const foundation::u64 kernel_end = address_of(_kernel_end);
    const foundation::u64 stack_start = address_of(_stack_bottom);
    const foundation::u64 stack_end = address_of(_stack_top);
    const foundation::u64 heap_start = address_of(_heap_start);
    const foundation::u64 heap_end = address_of(_heap_end);
    if (kernel_end <= kernel_start || stack_end <= stack_start || heap_end <= heap_start) {
        return false;
    }

    // QEMU virt layout only, not S32G3 memory or MMU mappings.
    region_table[0].base = 0x09000000;
    region_table[0].size = 0x1000;
    region_table[0].kind = RegionKind::mmio;
    region_table[0].name = {pl011_name, sizeof(pl011_name) - 1};
    region_table[1].base = kernel_start;
    region_table[1].size = kernel_end - kernel_start;
    region_table[1].kind = RegionKind::kernel_image;
    region_table[1].name = {kernel_name, sizeof(kernel_name) - 1};
    region_table[2].base = stack_start;
    region_table[2].size = stack_end - stack_start;
    region_table[2].kind = RegionKind::stack;
    region_table[2].name = {stack_name, sizeof(stack_name) - 1};
    region_table[3].base = heap_start;
    region_table[3].size = heap_end - heap_start;
    region_table[3].kind = RegionKind::heap;
    region_table[3].name = {heap_name, sizeof(heap_name) - 1};
    if (!flightos::memory::region_map_valid(region_table, 4)) {
        return false;
    }

    if (arena.capacity() != heap_end - heap_start) return false;
    const auto first = arena.allocate(32, 16);
    const auto second = arena.allocate(64, 64);
    if (!first.ok() || !second.ok() ||
        reinterpret_cast<uintptr_t>(first.value) % 16 != 0 ||
        reinterpret_cast<uintptr_t>(second.value) % 64 != 0 ||
        arena.used() + arena.remaining() != arena.capacity()) {
        return false;
    }
    arena.reset();
    if (arena.used() != 0 || !arena.allocate(64, 16).ok()) {
        return false;
    }

    FixedPool<64, 8> pool{};
    foundation::Result<void*> blocks[8];
    for (foundation::usize i = 0; i < 8; ++i) {
        blocks[i] = pool.allocate();
        if (!blocks[i].ok()) {
            return false;
        }
    }
    if (pool.allocate().status != foundation::Status::insufficient_space || pool.in_use() != pool.capacity()) {
        return false;
    }
    void* reusable = blocks[0].value;
    if (pool.deallocate(reusable) != foundation::Status::ok) {
        return false;
    }
    const auto reused = pool.allocate();
    if (!reused.ok() || reused.value != reusable || pool.deallocate(reused.value) != foundation::Status::ok) {
        return false;
    }
    for (foundation::usize i = 1; i < 8; ++i) {
        if (pool.deallocate(blocks[i].value) != foundation::Status::ok) {
            return false;
        }
    }
    arena.reset();
    return pool.in_use() == 0 && pool.available() == pool.capacity();
}

void inc_counter(void* ctx) noexcept {
    foundation::u32* count = static_cast<foundation::u32*>(ctx);
    *count += 1U;
}

bool scheduler_self_test() noexcept {
    foundation::u32 a_count = 0;
    foundation::u32 b_count = 0;
    const auto a = self_test_sched.add_task(inc_counter, &a_count, {"a", 1});
    const auto b = self_test_sched.add_task(inc_counter, &b_count, {"b", 1});
    if (!a.ok() || !b.ok()) {
        return false;
    }
    if (self_test_sched.run_steps(4) != 4 || a_count != 2 || b_count != 2 || self_test_sched.total_dispatches() != 4) {
        return false;
    }
    return self_test_sched.complete_task(a.value) == foundation::Status::ok &&
           self_test_sched.complete_task(b.value) == foundation::Status::ok &&
           self_test_sched.active_count() == 0;
}

void halt() noexcept {
    for (;;) {
        asm volatile("wfe");
    }
}

}

extern "C" void flightos_kernel_main() {
    using flightos::platform::qemu_virt::write_cstr;
    using namespace flightos::platform::qemu_virt;
    const auto started = read_cntpct_el0();
    const auto frequency = read_cntfrq_el0();
    write_cstr("FlightOS " FLIGHTOS_VERSION "\n");
    write_cstr("TARGET: qemu-virt-aarch64\n");
#if FLIGHTOS_DIAGNOSTICS
    write_cstr("PROFILE: diagnostics\n");
#else
    write_cstr("PROFILE: normal\n");
#endif
    flightos_install_vectors();
    if (flightos_exception_selftest() != 1U) {
        write_cstr("EXC: FAIL\n");
        halt();
    }
    write_cstr("EXC: OK\n");
    const auto heap_start = address_of(_heap_start);
    const auto heap_end = address_of(_heap_end);
    if (heap_end <= heap_start) halt();
    flightos::memory::BumpAllocator arena(_heap_start, static_cast<foundation::usize>(heap_end-heap_start));
    if (!memory_self_test(arena)) {
        write_cstr("MEM: FAIL\n");
        halt();
    }
    write_cstr("MEM: OK\n");
    if (!flightos::platform::qemu_virt::init_gic_and_timer(100U)) {
        write_cstr("TIMER: FAIL\n");
        halt();
    }
    // The assembly probe holds a known value in x18 across real emulated
    // timer IRQs and cannot wait indefinitely, even if the counter stalls.
    const auto irq_test=flightos_irq_register_selftest(&timer_tick_count,frequency,100000000ULL);
    if (irq_test==2U) {
        write_cstr("IRQ REG: FAIL\n");
        halt();
    }
    if (irq_test!=1U || timer_ticks()<3U) {
        write_cstr("TIMER: FAIL\n");
        halt();
    }
    write_cstr("IRQ REG: OK\n");
    write_cstr("TIMER: OK\n");
    if (!scheduler_self_test()) {
        write_cstr("SCHED: FAIL\n");
        halt();
    }
    write_cstr("SCHED: OK\n");
    if (!ipc_self_test()) {
        write_cstr("IPC: FAIL\n");
        halt();
    }
    write_cstr("IPC: OK\n");
    if (!service_self_test()) {
        write_cstr("SVC: FAIL\n");
        halt();
    }
    write_cstr("SVC: OK\n");
    if (!telemetry_self_test()) {
        write_cstr("TLM: FAIL\n");
        halt();
    }
    write_cstr("TLM: OK\n");
#if FLIGHTOS_DIAGNOSTICS
    if (!flightos::tests::offline_frame_test()) {
        write_cstr("COMMS: FAIL\n");
        halt();
    }
    write_cstr("COMMS: OK\n");
    if (!flightos::tests::pcie_endpoint_checks::run()) {
        write_cstr("PCIE ENDPOINT MOCK: FAIL\n");
        halt();
    }
    write_cstr("PCIE ENDPOINT MOCK: OK\n");
    if (!flightos::tests::pcie_root_checks::run()) {
        write_cstr("PCIE ROOT MOCK: FAIL\n");
        halt();
    }
    write_cstr("PCIE ROOT MOCK: OK\n");
    if (!flightos::tests::pcie_checks::run()) {
        write_cstr("PCIE MOCK: FAIL\n");
        halt();
    }
    write_cstr("PCIE MOCK: OK\n");
    if (!flightos::tests::usb_checks::run()) {
        write_cstr("USB MOCK: FAIL\n");
        halt();
    }
    write_cstr("USB MOCK: OK\n");
    if (!flightos::tests::fn990_checks::run()) {
        write_cstr("MODEM MOCK: FAIL\n");
        halt();
    }
    write_cstr("MODEM MOCK: OK\n");
#endif
    const auto boot_time = flightos::live::elapsed_ns(started, read_cntpct_el0(), frequency);
    constexpr char firmware[] = FLIGHTOS_VERSION;
    if (!boot_time.ok() ||
        !flightos::live::publish_boot(live_store, {firmware, sizeof(firmware)-1}, boot_time.value, true) ||
        !flightos::live::sample_heap(live_store, arena, boot_time.value)) {
        write_cstr("LIVE: FAIL\n");
        halt();
    }
    write_cstr("LIVE: OK\n");
    write_cstr("BOOT: OK\n");
    // Sample the running kernel on the foreground context. Timer IRQs only wake it.
    flightos_enable_irq();
    auto last = boot_time.value;
    for (;;) {
        const auto now = flightos::live::elapsed_ns(started, read_cntpct_el0(), frequency);
        if (!now.ok() || now.value < last) {
            write_cstr("LIVE: FAIL\n");
            halt();
        }
        if (now.value - last >= 1000000000ULL) {
            if (!flightos::live::sample_heap(live_store, arena, now.value)) halt();
            const auto sample = live_store.sample(flightos::offline::Id::memory_available_bytes);
            if (!sample.ok() || sample.value.validity != flightos::offline::Validity::valid) halt();
            write_cstr("LIVE HEAP NS: 0x");
            write_hex64(sample.value.timestamp);
            write_cstr(" BYTES: 0x");
            write_hex64(flightos::diagnostics::read_le64(sample.value.value.bytes));
            write_cstr("\n");
            last = now.value;
        }
        asm volatile("wfi");
    }
}
