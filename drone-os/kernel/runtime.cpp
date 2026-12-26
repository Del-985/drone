#include "types.hpp"

// GCC may emit this call for aggregate initialization in freestanding builds.
// Volatile stores prevent loop-to-memset optimization from recursing into itself.
extern "C" void* memset(void* destination, int value, foundation::usize count) noexcept {
    auto* bytes = static_cast<volatile foundation::u8*>(destination);
    const auto byte = static_cast<foundation::u8>(value);
    for (foundation::usize i = 0; i < count; ++i) bytes[i] = byte;
    return destination;
}

// Aggregate copies may also be emitted as calls, particularly with strict alignment.
extern "C" void* memcpy(void* destination, const void* source, foundation::usize count) noexcept {
    auto* dst = static_cast<volatile foundation::u8*>(destination);
    const auto* src = static_cast<const volatile foundation::u8*>(source);
    for (foundation::usize i = 0; i < count; ++i) dst[i] = src[i];
    return destination;
}
