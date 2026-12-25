#pragma once
#include "../include/diagnostic_history.hpp"
namespace landos::tests {
constexpr bool history_test() {
    DiagnosticHistory<2> h;
    using foundation::Status;
    return h.size()==0 && !h.get(0).ok() &&
        h.append({1,2})==Status::ok &&
        h.append({3,4})==Status::ok &&
        h.append({5,6})==Status::insufficient_space &&
        h.size()==2 && h.get(0).value.code==1 &&
        h.get(1).value.count==4 && !h.get(2).ok();
}
static_assert(history_test());
}
