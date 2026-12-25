#pragma once
#include "../include/offline_telemetry_dictionary.hpp"
namespace flightos::tests {
static_assert(offline::count==100);
static_assert(offline::unique());
static_assert(offline::initialized(offline::State{}));
}
