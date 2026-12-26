#pragma once
#include "../diagnostics/offline_recorder.hpp"

namespace flightos::live {
using namespace offline;

// Single writer and reader on the same execution context. No interrupt writers.
template<Id> struct FieldTraits;
#define FLIGHTOS_OFFLINE_FIELD(id, name, cpp_type, category, unit) \
    template<> struct FieldTraits<Id::name> { \
        using value_type = cpp_type; \
        static constexpr auto member = &State::name; \
    };
#include "../include/offline_fields.def"
#undef FLIGHTOS_OFFLINE_FIELD

class Store {
    State state_{};
public:
    template<Id id, class T>
    constexpr foundation::Status publish(const T& value, u64 timestamp) noexcept {
        using Traits = FieldTraits<id>;
        static_assert(TypeOf<T>::value == TypeOf<typename Traits::value_type>::value);
        auto& field = state_.*Traits::member;
        const auto definition = describe(static_cast<u16>(id));
        if (!valid_value(definition.value, pack(value), Validity::valid) ||
            timestamp < field.record_timestamp) return foundation::Status::invalid_argument;
        field.value = value;
        field.record_timestamp = timestamp;
        field.validity = Validity::valid;
        return foundation::Status::ok;
    }

    template<Id id>
    constexpr foundation::Status mark_missing(Validity validity, u64 timestamp) noexcept {
        auto& field = state_.*FieldTraits<id>::member;
        if ((validity != Validity::invalid && validity != Validity::unavailable) ||
            timestamp < field.record_timestamp) return foundation::Status::invalid_argument;
        field.value = {};
        field.record_timestamp = timestamp;
        field.validity = validity;
        return foundation::Status::ok;
    }

    constexpr foundation::Result<diagnostics::OfflineRecord> sample(Id id) const noexcept {
        switch (id) {
#define FLIGHTOS_OFFLINE_FIELD(number, name, cpp_type, cat, unit) \
        case Id::name: { \
            const auto& field = state_.name; \
            return {foundation::Status::ok, {field.record_timestamp, \
                field.validity == Validity::valid ? pack(field.value) : missing(TypeOf<cpp_type>::value), \
                number, Category::cat, field.validity}}; \
        }
#include "../include/offline_fields.def"
#undef FLIGHTOS_OFFLINE_FIELD
        }
        return {foundation::Status::invalid_argument, {}};
    }
};
}
