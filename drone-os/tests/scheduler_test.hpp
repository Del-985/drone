#pragma once

#include "../scheduler/cooperative_scheduler.hpp"

namespace flightos::tests {

struct TestTrace {
    char order[8]{};
    foundation::usize count = 0;
};

inline void task_a(void* ctx) noexcept {
    TestTrace* trace = static_cast<TestTrace*>(ctx);
    if (trace->count < 8) {
        trace->order[trace->count++] = 'A';
    }
}

inline void task_b(void* ctx) noexcept {
    TestTrace* trace = static_cast<TestTrace*>(ctx);
    if (trace->count < 8) {
        trace->order[trace->count++] = 'B';
    }
}

struct TaskLifetime {
    scheduler::CooperativeScheduler<1,2>* sched{};
    foundation::u32 id{};
    bool checked{};
};
inline void self_complete(void* ctx) noexcept {
    auto& life=*static_cast<TaskLifetime*>(ctx);
    using foundation::Status;
    life.checked=life.sched->complete_task(life.id)==Status::ok &&
        life.sched->add_task(self_complete,ctx,{"other",5}).status==Status::insufficient_space &&
        life.sched->run_once()==Status::invalid_argument;
}
inline bool task_lifetime_test() noexcept {
    using foundation::Status;
    scheduler::CooperativeScheduler<1,2> sched{};
    TaskLifetime life{&sched};
    const auto a=sched.add_task(self_complete,&life,{"first",5});
    if (!a.ok()) return false;
    life.id=a.value;
    if (sched.run_once()!=Status::ok || !life.checked || sched.active_count()!=0) return false;
    const auto b=sched.add_task(self_complete,&life,{"next",4});
    if (!b.ok() || !b.value || b.value==a.value ||
        sched.complete_task(a.value)!=Status::out_of_range ||
        sched.complete_task(b.value)!=Status::ok) return false;
    return sched.add_task(self_complete,&life,{"exhausted",9}).status==Status::insufficient_space;
}

inline bool run_scheduler_tests() noexcept {
    using flightos::scheduler::CooperativeScheduler;
    using foundation::Status;

    CooperativeScheduler<2> sched{};
    if (sched.capacity() != 2 || sched.active_count() != 0) {
        return false;
    }
    if (sched.run_once() != Status::out_of_range) {
        return false;
    }
    if (sched.add_task(nullptr, nullptr, {"bad", 3}).status != Status::invalid_argument) {
        return false;
    }
    if (sched.add_task(task_a, nullptr, {nullptr, 1}).status != Status::invalid_argument) {
        return false;
    }

    TestTrace trace{};
    const auto a = sched.add_task(task_a, &trace, {"task_a", 6});
    const auto b = sched.add_task(task_b, &trace, {"task_b", 6});
    if (!a.ok() || !b.ok() || a.value == b.value || sched.active_count() != 2) {
        return false;
    }
    if (sched.add_task(task_a, &trace, {"overflow", 8}).status != Status::insufficient_space) {
        return false;
    }

    if (sched.run_steps(4) != 4 || sched.total_dispatches() != 4 || trace.count != 4) {
        return false;
    }
    if (trace.order[0] != 'A' || trace.order[1] != 'B' ||
        trace.order[2] != 'A' || trace.order[3] != 'B') {
        return false;
    }

    if (sched.complete_task(a.value) != Status::ok || sched.active_count() != 1) {
        return false;
    }
    if (sched.complete_task(a.value) != Status::out_of_range) {
        return false;
    }
    if (sched.complete_task(999U) != Status::out_of_range) {
        return false;
    }
    if (sched.run_steps(2) != 2 || trace.order[4] != 'B' || trace.order[5] != 'B') {
        return false;
    }
    if (sched.complete_task(b.value) != Status::ok || sched.active_count() != 0) {
        return false;
    }
    if (sched.run_once() != Status::out_of_range) {
        return false;
    }
    // Completed slots are reusable.
    const auto d = sched.add_task(task_a, &trace, {"d", 1});
    return d.ok() && d.value != a.value && d.value != b.value && sched.run_once() == Status::ok && task_lifetime_test();
}

}
