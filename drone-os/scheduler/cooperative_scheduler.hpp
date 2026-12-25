#pragma once

#include "result.hpp"
#include "status.hpp"
#include "text_view.hpp"
#include "types.hpp"

namespace flightos::scheduler {

using TaskFn = void (*)(void* context) noexcept;

enum class TaskState : foundation::u8 {
    unused,
    ready,
    completed
};

struct TaskSlot {
    TaskFn fn = nullptr;
    void* context = nullptr;
    foundation::u64 runs = 0;
    foundation::u32 id = 0;
    TaskState state = TaskState::unused;
    foundation::TextView name{nullptr, 0};
};

template <foundation::usize MaxTasks = 8>
class CooperativeScheduler {
    static_assert(MaxTasks > 0, "CooperativeScheduler requires MaxTasks > 0");

public:
    constexpr CooperativeScheduler() noexcept = default;

    constexpr foundation::Result<foundation::u32> add_task(
        TaskFn fn,
        void* context,
        foundation::TextView name) noexcept {
        if (fn == nullptr || !name.valid()) {
            return {foundation::Status::invalid_argument, 0};
        }
        for (foundation::usize i = 0; i < MaxTasks; ++i) {
            if (tasks_[i].state == TaskState::unused) {
                const foundation::u32 id = next_id_++;
                tasks_[i].fn = fn;
                tasks_[i].context = context;
                tasks_[i].runs = 0;
                tasks_[i].id = id;
                tasks_[i].state = TaskState::ready;
                tasks_[i].name = name;
                ++active_count_;
                return {foundation::Status::ok, id};
            }
        }
        return {foundation::Status::insufficient_space, 0};
    }

    foundation::Status run_once() noexcept {
        for (foundation::usize offset = 0; offset < MaxTasks; ++offset) {
            const foundation::usize idx = (cursor_ + offset) % MaxTasks;
            if (tasks_[idx].state == TaskState::ready) {
                cursor_ = (idx + 1U) % MaxTasks;
                tasks_[idx].runs += 1U;
                tasks_[idx].fn(tasks_[idx].context);
                ++total_dispatches_;
                return foundation::Status::ok;
            }
        }
        return foundation::Status::out_of_range;
    }

    foundation::usize run_steps(foundation::usize steps) noexcept {
        foundation::usize executed = 0;
        while (executed < steps && run_once() == foundation::Status::ok) {
            ++executed;
        }
        return executed;
    }

    constexpr foundation::Status complete_task(foundation::u32 id) noexcept {
        for (foundation::usize i = 0; i < MaxTasks; ++i) {
            if (tasks_[i].id == id && tasks_[i].state == TaskState::ready) {
                tasks_[i].state = TaskState::completed;
                --active_count_;
                return foundation::Status::ok;
            }
        }
        return foundation::Status::out_of_range;
    }

    constexpr foundation::usize active_count() const noexcept { return active_count_; }
    constexpr foundation::u64 total_dispatches() const noexcept { return total_dispatches_; }
    constexpr foundation::usize capacity() const noexcept { return MaxTasks; }

private:
    TaskSlot tasks_[MaxTasks]{};
    foundation::usize cursor_ = 0;
    foundation::usize active_count_ = 0;
    foundation::u64 total_dispatches_ = 0;
    foundation::u32 next_id_ = 1;
};

}
