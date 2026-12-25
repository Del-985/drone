#pragma once
#include "../include/diagnostic_record.hpp"
namespace flightos::tests {
using namespace diagnostics;
static_assert(valid({Severity::information, {"test",4}}));
static_assert(!valid({Severity::error, {nullptr,1}}));
static_assert(valid({Severity::warning, {nullptr,0}}));
static_assert(!valid({static_cast<Severity>(255), {"",0}}));
}
