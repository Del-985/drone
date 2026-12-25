#pragma once
namespace foundation {
struct TextView { const char* data; unsigned long size; constexpr bool valid() const noexcept { return data != nullptr || size == 0; } };
constexpr bool equal(TextView a, TextView b) noexcept { if (!a.valid() || !b.valid() || a.size != b.size) return false; for (unsigned long i=0;i<a.size;++i) if(a.data[i]!=b.data[i]) return false; return true; }
}
