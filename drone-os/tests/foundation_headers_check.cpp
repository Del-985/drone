#include "types.hpp"
#include "status.hpp"
#include "result.hpp"
#include "checked_math.hpp"
#include "fixed_array.hpp"
#include "text_view.hpp"
#include "version.hpp"

#include "diagnostic_record.hpp"
#include "diagnostic_summary.hpp"
#include "offline_review.hpp"
#include "telemetry_schema.hpp"
#include "offline_telemetry_dictionary.hpp"

static_assert(foundation::major == 0 && foundation::minor == 2 && foundation::patch == 0);
static_assert(foundation::checked_add(1, 2).ok());
static_assert(foundation::checked_multiply(3, 7).value == 21);
static_assert(foundation::FixedArray<foundation::u32, 2>{}.size() == 2);
static_assert(foundation::equal({"ok", 2}, {"ok", 2}));
