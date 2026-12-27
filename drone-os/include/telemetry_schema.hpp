#pragma once
#include "types.hpp"
#include "result.hpp"
#include "text_view.hpp"
namespace flightos::telemetry {
using namespace foundation;
inline constexpr u16 schema_version=1;
enum class Variable : u16 { diagnostic_information=1, diagnostic_warnings=2, diagnostic_errors=3, test_cases_passed=4, test_cases_failed=5, invalid_records=6 };
enum class Category : u8 { diagnostics, verification };
enum class Unit : u8 { count };
enum class Validity : u8 { unavailable = 0, valid = 1, invalid = 2 };
struct Definition { Variable id; TextView name; Category category; Unit unit; };
inline constexpr Definition definitions[]={
    {Variable::diagnostic_information,{"diagnostic_information",22},Category::diagnostics,Unit::count},
    {Variable::diagnostic_warnings,{"diagnostic_warnings",19},Category::diagnostics,Unit::count},
    {Variable::diagnostic_errors,{"diagnostic_errors",17},Category::diagnostics,Unit::count},
    {Variable::test_cases_passed,{"test_cases_passed",17},Category::verification,Unit::count},
    {Variable::test_cases_failed,{"test_cases_failed",17},Category::verification,Unit::count},
    {Variable::invalid_records,{"invalid_records",15},Category::verification,Unit::count}
};
constexpr Result<Definition> describe(Variable id) noexcept {
    for (const auto& d:definitions) if(d.id==id) return {Status::ok,d};
    return {Status::invalid_argument,{}};
}
struct Sample { Variable id; u64 value; u64 synthetic_sequence; Validity validity; };
constexpr bool valid_sample(Sample s) noexcept {
    return describe(s.id).ok() && (s.validity==Validity::valid ||
        ((s.validity==Validity::unavailable || s.validity==Validity::invalid) && s.value==0));
}
}
