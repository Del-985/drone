#pragma once
#include "types.hpp"

namespace flightos::usb::s32g3 {
// Public Linux s32g2/s32g3 device-tree USB resources. These are region
// descriptions only, not mapped pointers or permission to access registers.
inline constexpr foundation::u64 controller_base = 0x44064000;
inline constexpr foundation::u64 usbmisc_base = 0x44064200;
inline constexpr foundation::usize controller_bytes = 0x200;
inline constexpr foundation::usize usbmisc_bytes = 0x200;
inline constexpr foundation::u32 controller_spi_index = 211;
inline constexpr foundation::u32 wake_spi_index = 212;
// Controller capability discovery, clock/reset, ULPI PHY, VBUS, interrupts
// and DMA coherency require board-level integration. No physical MMIO here.
}
