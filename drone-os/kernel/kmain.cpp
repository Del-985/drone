#include "checked_math.hpp"
#include "version.hpp"
#include "drivers/pl011_uart.hpp"

static_assert(foundation::major == 0 && foundation::minor == 2);
static_assert(foundation::checked_add(1, 2).ok());

extern "C" void flightos_kernel_main() {
    using flightos::platform::qemu_virt::write_cstr;

    write_cstr("FlightOS 0.3.0-dev\n");
    write_cstr("TARGET: qemu-virt-aarch64\n");
    write_cstr("BOOT: OK\n");

    for (;;) {
        asm volatile("wfe");
    }
}
