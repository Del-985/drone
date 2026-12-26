#pragma once
#include "telemetry_schema.hpp"
namespace flightos::offline {
enum class Category : foundation::u8 { diagnostics, software, maintenance, inventory, energy_records, airframe_records, communications_records, payload_records, fault_records, history };
enum class Unit : foundation::u8 { count };
template<class T> struct Field {
    T value{};
    foundation::u64 record_timestamp{};
    telemetry::Validity validity{telemetry::Validity::unavailable};
};

using Counter = Field<foundation::u64>;

struct State {
#define FLIGHTOS_OFFLINE_FIELD(id, name, category, unit) Counter name{};
#include "offline_fields.def"
#undef FLIGHTOS_OFFLINE_FIELD
};

struct Definition {
    foundation::u16 id;
    foundation::TextView name;
    Category category;
    Unit unit;
    Counter State::*member;
};

inline constexpr Definition dictionary[] = {
#define FLIGHTOS_OFFLINE_FIELD(id, name, category, unit) \
    {id, {#name, sizeof(#name) - 1}, Category::category, Unit::unit, &State::name},
#include "offline_fields.def"
#undef FLIGHTOS_OFFLINE_FIELD
};

inline constexpr foundation::usize count=sizeof(dictionary)/sizeof(dictionary[0]);
constexpr bool unique() noexcept {
    for(foundation::usize i=0;i<count;++i)
        for(foundation::usize j=i+1;j<count;++j)
            if(dictionary[i].id==dictionary[j].id || foundation::equal(dictionary[i].name,dictionary[j].name)) return false;
    return true;
}

constexpr bool initialized(const State& s) noexcept {
    for (const auto& definition : dictionary) {
        const auto& field = s.*definition.member;
        if (field.value != 0 || field.record_timestamp != 0 ||
            field.validity != telemetry::Validity::unavailable)
            return false;
    }
    return true;
}
}
