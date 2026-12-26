#include "../drone-os/tests/fn990a40_test.hpp"
#include "../drone-os/tests/usb_host_test.hpp"
#include "../drone-os/tests/pcie_test.hpp"
#include "../drone-os/tests/pcie_root_port_test.hpp"
#include "../drone-os/tests/pcie_endpoint_test.hpp"
#include "../drone-os/tests/live_store_test.hpp"
#include "../drone-os/tests/offline_frame_test.hpp"
#include "../drone-os/tests/offline_dictionary_test.hpp"
#include "../drone-os/tests/telemetry_schema_test.hpp"
#include "../drone-os/tests/interface_boundary_test.hpp"
#include "../drone-os/tests/offline_review_test.hpp"
#include "../drone-os/tests/diagnostic_summary_test.hpp"
#include "../drone-os/tests/memory_test.hpp"
#include "../drone-os/tests/scheduler_test.hpp"
#include "../drone-os/tests/diagnostic_contract.hpp"
#include "../drone-os/tests/system_interfaces_test.hpp"
#include "../drone-os/tests/offline_recorder_test.hpp"
#include "version.hpp"
#include "status.hpp"
#include "text_view.hpp"
#include "checked_math.hpp"
#include "fixed_array.hpp"
// LandOS (ground-os/) tests are suspended and intentionally decoupled from this host smoke runner.
using namespace foundation;
static_assert(major == 0 && minor == 2 && patch == 0);
static_assert(equal({"abc",3},{"abc",3}));
static_assert(!equal({"abc",3},{"abd",3}));
static_assert(!equal({nullptr,1},{nullptr,1}));
static_assert(equal({nullptr,0},{"",0}));
static_assert(checked_add(UINT64_MAX,1).status == Status::out_of_range);
static_assert(checked_add(UINT64_MAX,0).value == UINT64_MAX);
static_assert(checked_multiply(UINT64_MAX,2).status == Status::out_of_range);
static_assert(checked_multiply(0,UINT64_MAX).value == 0);
static_assert(checked_multiply(3,7).value == 21);
constexpr bool array_test() {
    FixedArray<u32,2> a{};
    return a.size()==2 && a.get(0).value==0 &&
        a.set(1,42)==Status::ok && a.get(1).value==42 &&
        a.set(2,99)==Status::out_of_range && !a.get(2).ok() &&
        a.get(1).value==42;
}
static_assert(array_test());
int main() {
    return flightos::tests::pcie_endpoint_checks::run() && flightos::tests::pcie_root_checks::run() && flightos::tests::pcie_checks::run() && flightos::tests::usb_checks::run() && flightos::tests::fn990_checks::run() && flightos::tests::live_checks::run() && array_test() && flightos::tests::memory_test() &&
        flightos::tests::run_scheduler_tests() &&
flightos::tests::run_system_interfaces_tests() &&
        flightos::tests::run_offline_recorder_tests() &&
        flightos::tests::offline_frame_test() &&
        equal({"monitor",7},{"monitor",7}) ? 0 : 1;
}
