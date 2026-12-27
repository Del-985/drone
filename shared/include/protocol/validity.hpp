#pragma once
#include "types.hpp"
namespace flightos::telemetry {
enum class Validity : foundation::u8 { unavailable = 0, valid = 1, invalid = 2 };
}
