#pragma once
#include "../include/offline_review.hpp"
namespace flightos::tests {
constexpr bool review_test() {
    using namespace review;
    using foundation::Status;
    foundation::FixedArray<ReviewRecord,2> records{};
    if (records.set(1,{7,ReviewState::reviewed,{}})!=Status::ok) return false;
    return !valid({}) && find(records,0).status==Status::invalid_argument &&
        find(records,8).status==Status::out_of_range &&
        find(records,7).ok() && find(records,7).value==1;
}
static_assert(review_test());
}
