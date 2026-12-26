#pragma once

#include "types.hpp"

// QEMU virt GICv2 and ARM generic timer addresses only; not for NXP S32G-VNP-RDB3.
namespace flightos::platform::qemu_virt {

inline constexpr foundation::u64 gicd_base = 0x08000000ULL;
inline constexpr foundation::u64 gicc_base = 0x08010000ULL;

inline constexpr foundation::u64 gicd_ctlr = gicd_base + 0x000ULL;
inline constexpr foundation::u64 gicd_isenabler0 = gicd_base + 0x100ULL;
inline constexpr foundation::u64 gicd_ipriorityr = gicd_base + 0x400ULL;

inline constexpr foundation::u64 gicc_ctlr = gicc_base + 0x000ULL;
inline constexpr foundation::u64 gicc_pmr = gicc_base + 0x004ULL;
inline constexpr foundation::u64 gicc_iar = gicc_base + 0x00CULL;
inline constexpr foundation::u64 gicc_eoir = gicc_base + 0x010ULL;

// Non-secure physical timer PPI 14 maps to GIC INTID 30.
inline constexpr foundation::u32 timer_intid = 30U;

inline void mmio_write32_irq(foundation::u64 addr, foundation::u32 value) noexcept {
    volatile foundation::u32* reg = reinterpret_cast<volatile foundation::u32*>(addr);
    *reg = value;
}

inline foundation::u32 mmio_read32_irq(foundation::u64 addr) noexcept {
    const volatile foundation::u32* reg = reinterpret_cast<const volatile foundation::u32*>(addr);
    return *reg;
}

inline void mmio_write8_irq(foundation::u64 addr, foundation::u8 value) noexcept {
    volatile foundation::u8* reg = reinterpret_cast<volatile foundation::u8*>(addr);
    *reg = value;
}

inline foundation::u64 read_cntfrq_el0() noexcept {
    foundation::u64 value = 0;
    asm volatile("mrs %0, cntfrq_el0" : "=r"(value));
    return value;
}

inline foundation::u64 read_cntpct_el0() noexcept {
    foundation::u64 value = 0;
    asm volatile("isb; mrs %0, cntpct_el0" : "=r"(value) : : "memory");
    return value;
}

inline void write_cntp_tval_el0(foundation::u64 value) noexcept {
    asm volatile("msr cntp_tval_el0, %0" : : "r"(value));
}

inline void write_cntp_ctl_el0(foundation::u64 value) noexcept {
    asm volatile("msr cntp_ctl_el0, %0" : : "r"(value));
}

inline foundation::u64 timer_interval_ticks = 0;
inline volatile foundation::u64 timer_tick_count = 0;

inline bool init_gic_and_timer(foundation::u32 hz) noexcept {
    if (hz == 0U) {
        return false;
    }
    const foundation::u64 freq = read_cntfrq_el0();
    if (freq == 0U) {
        return false;
    }
    timer_interval_ticks = freq / static_cast<foundation::u64>(hz);
    if (timer_interval_ticks == 0U) {
        timer_interval_ticks = 1U;
    }
    timer_tick_count = 0;

    mmio_write32_irq(gicd_ctlr, 0U);
    mmio_write8_irq(gicd_ipriorityr + timer_intid, 0x80U);
    mmio_write32_irq(gicd_isenabler0, 1U << timer_intid);
    mmio_write32_irq(gicd_ctlr, 1U);

    mmio_write32_irq(gicc_pmr, 0xFFU);
    mmio_write32_irq(gicc_ctlr, 1U);

    write_cntp_tval_el0(timer_interval_ticks);
    write_cntp_ctl_el0(1U);
    return true;
}

inline void handle_irq() noexcept {
    const foundation::u32 iar = mmio_read32_irq(gicc_iar);
    const foundation::u32 intid = iar & 0x3FFU;
    if (intid == timer_intid) {
        timer_tick_count = timer_tick_count + 1U;
        write_cntp_tval_el0(timer_interval_ticks);
    }
    if (intid < 1020U) {
        mmio_write32_irq(gicc_eoir, iar);
    }
}

inline foundation::u64 timer_ticks() noexcept {
    return timer_tick_count;
}

}
