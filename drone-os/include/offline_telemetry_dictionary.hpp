#pragma once
#include "telemetry_schema.hpp"

namespace flightos::offline {
using foundation::u8;
using foundation::u16;
using foundation::u32;
using foundation::u64;
using foundation::usize;
using telemetry::Validity;

inline constexpr u16 schema_version = 2;
enum class Category : u8 { diagnostics, software, maintenance, inventory };
enum class Unit : u8 { none, count };
enum class Type : u8 { boolean = 1, uint16, uint32, uint64, identifier, reset_reason };
enum class ResetReason : u8 { unknown, power_on, software, watchdog, brownout, external };

inline constexpr usize value_capacity = 32;

// Bounded printable ASCII identifiers. Construction rejects oversized input.
struct Identifier {
    u8 length{};
    char bytes[value_capacity]{};
    static constexpr foundation::Result<Identifier> from(foundation::TextView text) noexcept {
        Identifier result{};
        if (!text.valid() || text.size == 0 || text.size > value_capacity)
            return {foundation::Status::invalid_argument, {}};
        for (usize i = 0; i < text.size; ++i) {
            if (text.data[i] < 32 || text.data[i] > 126)
                return {foundation::Status::invalid_argument, {}};
            result.bytes[i] = text.data[i];
        }
        result.length = static_cast<u8>(text.size);
        return {foundation::Status::ok, result};
    }
};

template<class T> struct Field {
    T value{};
    u64 record_timestamp{}; // Monotonic nanoseconds since boot.
    Validity validity{Validity::unavailable};
};

enum class Id : u16 {
#define FLIGHTOS_OFFLINE_FIELD(id, name, type, category, unit) name = id,
#include "offline_fields.def"
#undef FLIGHTOS_OFFLINE_FIELD
};

template<class T> struct TypeOf;
template<> struct TypeOf<bool> { static constexpr Type value = Type::boolean; };
template<> struct TypeOf<u16> { static constexpr Type value = Type::uint16; };
template<> struct TypeOf<u32> { static constexpr Type value = Type::uint32; };
template<> struct TypeOf<u64> { static constexpr Type value = Type::uint64; };
template<> struct TypeOf<Identifier> { static constexpr Type value = Type::identifier; };
template<> struct TypeOf<ResetReason> { static constexpr Type value = Type::reset_reason; };

struct State {
#define FLIGHTOS_OFFLINE_FIELD(id, name, type, category, unit) Field<type> name{};
#include "offline_fields.def"
#undef FLIGHTOS_OFFLINE_FIELD
};

struct Definition {
    Id id{};
    foundation::TextView name{};
    Category category{};
    Unit unit{};
    Type type{};
};

inline constexpr Definition dictionary[] = {
#define FLIGHTOS_OFFLINE_FIELD(id, name, type, category, unit) \
    {Id::name, {#name, sizeof(#name)-1}, Category::category, Unit::unit, TypeOf<type>::value},
#include "offline_fields.def"
#undef FLIGHTOS_OFFLINE_FIELD
};
inline constexpr usize count = sizeof(dictionary) / sizeof(dictionary[0]);

constexpr bool unique() noexcept {
    for (usize i=0; i<count; ++i)
        for (usize j=i+1; j<count; ++j)
            if (dictionary[i].id == dictionary[j].id ||
                foundation::equal(dictionary[i].name, dictionary[j].name)) return false;
    return true;
}
static_assert(unique());

constexpr foundation::Result<Definition> describe(u16 id) noexcept {
    for (const auto& def : dictionary)
        if (static_cast<u16>(def.id) == id) return {foundation::Status::ok, def};
    return {foundation::Status::invalid_argument, {}};
}

// Explicit wire representation. No C++ object layout is transmitted.
struct Value {
    Type type{};
    u8 length{};
    u8 bytes[value_capacity]{};
};

constexpr Value integer_value(Type type, u8 length, u64 value) noexcept {
    Value result{};
    result.type = type;
    result.length = length;
    for (usize i=0; i<length && i<8; ++i)
        result.bytes[i] = static_cast<u8>(value >> (8*i));
    return result;
}
constexpr Value pack(bool v) noexcept { return integer_value(Type::boolean, 1, v); }
constexpr Value pack(u16 v) noexcept { return integer_value(Type::uint16, 2, v); }
constexpr Value pack(u32 v) noexcept { return integer_value(Type::uint32, 4, v); }
constexpr Value pack(u64 v) noexcept { return integer_value(Type::uint64, 8, v); }
constexpr Value pack(ResetReason v) noexcept {
    return integer_value(Type::reset_reason, 1, static_cast<u8>(v));
}
constexpr Value pack(const Identifier& v) noexcept {
    Value result{};
    result.type = Type::identifier;
    result.length = v.length;
    for (usize i=0; i<v.length && i<value_capacity; ++i)
        result.bytes[i] = static_cast<u8>(v.bytes[i]);
    return result;
}
constexpr Value missing(Type type) noexcept {
    Value result{};
    result.type = type;
    return result;
}

constexpr bool valid_value(const Definition& def, const Value& v, Validity validity) noexcept {
    if (v.type != def.type || v.length > value_capacity) return false;
    for (usize i=v.length; i<value_capacity; ++i)
        if (v.bytes[i] != 0) return false;
    if (validity != Validity::valid)
        return (validity == Validity::unavailable || validity == Validity::invalid) &&
               v.length == 0;
    switch (v.type) {
    case Type::boolean: return v.length == 1 && v.bytes[0] <= 1;
    case Type::uint16: return v.length == 2;
    case Type::uint32: return v.length == 4;
    case Type::uint64: return v.length == 8;
    case Type::reset_reason:
        return v.length == 1 && v.bytes[0] <= static_cast<u8>(ResetReason::external);
    case Type::identifier:
        if (v.length == 0) return false;
        for (usize i=0; i<v.length; ++i)
            if (v.bytes[i] < 32 || v.bytes[i] > 126) return false;
        return true;
    }
    return false;
}
}
