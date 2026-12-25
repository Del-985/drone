#include "version.hpp"
#include "status.hpp"
#include "text_view.hpp"
using namespace foundation;
static_assert(major == 0 && minor == 2);
static_assert(equal({"abc",3},{"abc",3}));
static_assert(!equal({"abc",3},{"abd",3}));
static_assert(!equal({nullptr,1},{nullptr,1}));
static_assert(equal({nullptr,0},{"",0}));
int main() { return equal({"monitor",7},{"monitor",7}) && Status::ok != Status::out_of_range ? 0 : 1; }
