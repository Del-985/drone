#include "types.hpp"

// GCC may emit this call for aggregate initialization in freestanding builds.
// Volatile stores prevent loop-to-memset optimization from recursing into itself.
extern "C" void* memset(void* destination, int value, foundation::usize count) noexcept {
    auto* bytes = static_cast<volatile foundation::u8*>(destination);
    const auto byte = static_cast<foundation::u8>(value);
    for (foundation::usize i = 0; i < count; ++i) bytes[i] = byte;
    return destination;
}
