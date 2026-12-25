#pragma once

#include <stdint.h>

namespace flightos::platform::qemu_virt {

// QEMU virt PL011 UART0 only; this base address is not an S32G-VNP-RDB3 mapping.
inline constexpr uintptr_t uart0_base = 0x09000000;
inline constexpr uintptr_t DR = 0x00;
inline constexpr uintptr_t FR = 0x18;
inline constexpr uint32_t TXFF = 1u << 5;

inline volatile uint32_t& register_at(uintptr_t offset) noexcept {
    return *reinterpret_cast<volatile uint32_t*>(uart0_base + offset);
}

inline void write_byte(char c) noexcept {
    while ((register_at(FR) & TXFF) != 0) {
        asm volatile("nop");
    }
    register_at(DR) = static_cast<uint32_t>(static_cast<uint8_t>(c));
}

inline void write_cstr(const char* s) noexcept {
    if (s == nullptr) {
        return;
    }
    while (*s != '\0') {
        if (*s == '\n') {
            write_byte('\r');
        }
        write_byte(*s);
        ++s;
    }
}

}
