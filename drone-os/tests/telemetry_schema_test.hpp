#pragma once
#include "../include/telemetry_schema.hpp"
namespace flightos::tests {
using namespace telemetry;
static_assert(schema_version==1);
static_assert(describe(Variable::diagnostic_errors).ok());
static_assert(equal(describe(Variable::diagnostic_errors).value.name,{"diagnostic_errors",17}));
static_assert(!describe(static_cast<Variable>(999)).ok());
static_assert(valid_sample({Variable::test_cases_passed,42,1,Validity::valid}));
static_assert(valid_sample({Variable::invalid_records,0,2,Validity::unavailable}));
static_assert(!valid_sample({Variable::invalid_records,1,2,Validity::unavailable}));
static_assert(!valid_sample({Variable::invalid_records,0,2,static_cast<Validity>(99)}));
constexpr bool unique_ids() {
    for (usize i=0;i<6;++i) for(usize j=i+1;j<6;++j)
        if(definitions[i].id==definitions[j].id) return false;
    return true;
}
static_assert(unique_ids());
}
