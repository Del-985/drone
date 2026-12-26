#pragma once
#include "../diagnostics/offline_recorder.hpp"

namespace flightos::tests::dictionary_checks {
using namespace offline;
static_assert(count == 10 && unique());
static_assert(!describe(1).ok() && !describe(9999).ok());
static_assert(describe(103).value.type == Type::boolean);
static_assert(describe(110).value.type == Type::identifier);
static_assert(describe(104).value.type == Type::reset_reason);
constexpr State initial{};
#define FLIGHTOS_OFFLINE_FIELD(id, name, cpp_type, category, unit) \
    static_assert(initial.name.record_timestamp == 0 && initial.name.validity == Validity::unavailable); \
    static_assert(describe(id).value.type == TypeOf<cpp_type>::value);
#include "../include/offline_fields.def"
#undef FLIGHTOS_OFFLINE_FIELD

static_assert(!initial.self_test_passed.value && initial.boot_count.value == 0 &&
              initial.firmware_version.value.length == 0 &&
              initial.reset_reason.value == ResetReason::unknown);
static_assert(!Identifier::from({"012345678901234567890123456789012",33}).ok());
static_assert(!Identifier::from({"\n",1}).ok());
static_assert(!Identifier::from({nullptr,1}).ok());
static_assert(Identifier::from({"01234567890123456789012345678901",32}).ok());
static_assert(valid_value(describe(103).value, pack(false), Validity::valid));
static_assert(valid_value(describe(103).value, missing(Type::boolean), Validity::unavailable));
static_assert(!valid_value(describe(103).value, pack(false), Validity::unavailable));
static_assert(!valid_value(describe(103).value, pack(u64{0}), Validity::valid));
static_assert(!valid_value(describe(104).value, pack(static_cast<ResetReason>(255)), Validity::valid));
}
