#pragma once
#include "telemetry_schema.hpp"
namespace flightos::offline {
enum class Category : foundation::u8 { diagnostics, software, maintenance, inventory, energy_records, airframe_records, communications_records, payload_records, fault_records, history };

// No offline fields are registered pending schema redesign.
inline constexpr foundation::usize count = 0;
struct Definition { Category category; };
}
