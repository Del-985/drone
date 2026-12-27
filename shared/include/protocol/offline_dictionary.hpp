#pragma once
#include "result.hpp"
#include "text_view.hpp"
#include "protocol/validity.hpp"

namespace flightos::offline {
using foundation::u8;
using foundation::u16;
using foundation::u32;
using foundation::u64;
using foundation::usize;
using i32 = int32_t;
using telemetry::Validity;

inline constexpr u16 schema_version = 3;
enum class Category : u8 {
    diagnostics = 0, software = 1, maintenance = 2, inventory = 3, energy_records = 4,
    airframe_records = 5, communications_records = 6, fault_records = 7, history = 8
};
enum class Unit : u8 { none, count, nanoseconds, bytes, hours, basis_points, millidegrees_celsius };
enum class Type : u8 {
    boolean = 1, uint16 = 2, uint32 = 3, uint64 = 4, identifier = 5, reset_reason = 6,
    int32 = 7, inspection_result = 8, update_result = 9, fault_severity = 10
};
enum class ResetReason : u8 { unknown = 0, power_on = 1, software = 2, watchdog = 3, brownout = 4, external = 5 };

enum class InspectionResult : u8 { unknown = 0, passed = 1, failed = 2, deferred = 3 };
enum class UpdateResult : u8 { unknown = 0, succeeded = 1, failed = 2, rolled_back = 3 };
enum class FaultSeverity : u8 { unknown = 0, informational = 1, warning = 2, error = 3, critical = 4 };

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

template<> struct TypeOf<i32> { static constexpr Type value = Type::int32; };
template<> struct TypeOf<InspectionResult> { static constexpr Type value = Type::inspection_result; };
template<> struct TypeOf<UpdateResult> { static constexpr Type value = Type::update_result; };
template<> struct TypeOf<FaultSeverity> { static constexpr Type value = Type::fault_severity; };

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
    for (const auto& def : dictionary)
        if (static_cast<u16>(def.id) == 0) return false;
    for (usize i=0; i<count; ++i)
        for (usize j=i+1; j<count; ++j)
            if (dictionary[i].id == dictionary[j].id ||
                foundation::equal(dictionary[i].name, dictionary[j].name)) return false;
    return true;
}
static_assert(unique());
constexpr bool units_valid() noexcept {
    for (const auto& def : dictionary) {
        if (def.unit == Unit::basis_points && def.type != Type::uint16) return false;
        if (def.unit == Unit::millidegrees_celsius && def.type != Type::int32) return false;
        if ((def.unit == Unit::nanoseconds || def.unit == Unit::bytes) && def.type != Type::uint64) return false;
        if (def.unit == Unit::hours && def.type != Type::uint32) return false;
        if (def.unit == Unit::count && def.type != Type::uint16 &&
            def.type != Type::uint32 && def.type != Type::uint64) return false;
    }
    return true;
}
static_assert(units_valid());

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
constexpr Value pack(i32 v) noexcept { return integer_value(Type::int32, 4, static_cast<u32>(v)); }
constexpr Value pack(InspectionResult v) noexcept {
    return integer_value(Type::inspection_result, 1, static_cast<u8>(v));
}
constexpr Value pack(UpdateResult v) noexcept {
    return integer_value(Type::update_result, 1, static_cast<u8>(v));
}
constexpr Value pack(FaultSeverity v) noexcept {
    return integer_value(Type::fault_severity, 1, static_cast<u8>(v));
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

constexpr u32 read_uint32(const Value& v) noexcept {
    u32 result = 0;
    for (usize i=0; i<4; ++i) result |= static_cast<u32>(v.bytes[i]) << (8*i);
    return result;
}

constexpr i32 read_int32(const Value& v) noexcept {
    const u32 raw = read_uint32(v);
    // Avoid an out-of-range unsigned-to-signed conversion.
    return raw <= 0x7fffffffU ? static_cast<i32>(raw)
        : -1 - static_cast<i32>(0xffffffffU - raw);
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
    case Type::uint16:
        return v.length == 2 &&
            (def.unit != Unit::basis_points ||
             (static_cast<u32>(v.bytes[0]) | (static_cast<u32>(v.bytes[1]) << 8)) <= 10000U);
    case Type::int32:
        return v.length == 4 &&
            (def.unit != Unit::millidegrees_celsius || read_int32(v) >= -273150);
    case Type::inspection_result:
        return v.length == 1 && v.bytes[0] <= static_cast<u8>(InspectionResult::deferred);
    case Type::update_result:
        return v.length == 1 && v.bytes[0] <= static_cast<u8>(UpdateResult::rolled_back);
    case Type::fault_severity:
        return v.length == 1 && v.bytes[0] <= static_cast<u8>(FaultSeverity::critical);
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

// Decode a present value only after type, representation and field-specific
// constraints have been validated. Missing records are handled by callers.
template<class T>
constexpr foundation::Result<T> unpack(const Definition& def, const Value& v) noexcept {
    constexpr auto type = TypeOf<T>::value;
    if (def.type != type || !valid_value(def, v, Validity::valid))
        return {foundation::Status::invalid_argument, {}};
    T result{};
    if constexpr (type == Type::identifier) {
        result.length = v.length;
        for (usize i = 0; i < v.length; ++i)
            result.bytes[i] = static_cast<char>(v.bytes[i]);
    } else if constexpr (type == Type::int32) {
        result = read_int32(v);
    } else {
        u64 raw = 0;
        for (usize i = 0; i < v.length; ++i)
            raw |= static_cast<u64>(v.bytes[i]) << (8*i);
        result = static_cast<T>(raw);
    }
    return {foundation::Status::ok, result};
}
}
