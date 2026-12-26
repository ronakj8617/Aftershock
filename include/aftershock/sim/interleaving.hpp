#pragma once

#include <coroutine>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "aftershock/sim/rng.hpp"

namespace aftershock {

/// Suspends the current cooperative thread and returns control to the
/// interleaving scheduler, which may then run another thread.
///
/// Every `co_await YieldAwaiter{}` is an explicit scheduling point, so the
/// scheduler controls the interleaving exactly and can reproduce it from a seed.
struct YieldAwaiter {
  bool await_ready() const noexcept { return false; }
  void await_suspend(std::coroutine_handle<>) const noexcept {}
  void await_resume() const noexcept {}
};

/// A cooperative thread, implemented as a C++20 coroutine.
///
/// The coroutine body runs when the scheduler first resumes it and suspends at
/// each `co_await YieldAwaiter{}`. This models concurrency without real
/// operating-system threads, which is what makes the interleaving explorable
/// and deterministic.
class Task {
 public:
  struct promise_type {
    Task get_return_object() noexcept {
      return Task{std::coroutine_handle<promise_type>::from_promise(*this)};
    }
    std::suspend_always initial_suspend() noexcept { return {}; }
    std::suspend_always final_suspend() noexcept { return {}; }
    void return_void() noexcept {}
    void unhandled_exception() noexcept { std::terminate(); }
  };

  Task() noexcept = default;
  explicit Task(std::coroutine_handle<promise_type> handle) noexcept : handle_(handle) {}

  Task(const Task&) = delete;
  Task& operator=(const Task&) = delete;

  Task(Task&& other) noexcept : handle_(other.handle_) { other.handle_ = {}; }
  Task& operator=(Task&& other) noexcept {
    if (this != &other) {
      if (handle_) {
        handle_.destroy();
      }
      handle_ = other.handle_;
      other.handle_ = {};
    }
    return *this;
  }

  ~Task() {
    if (handle_) {
      handle_.destroy();
    }
  }

  std::coroutine_handle<promise_type> handle() const noexcept { return handle_; }
  bool done() const noexcept { return handle_ && handle_.done(); }

 private:
  std::coroutine_handle<promise_type> handle_{};
};

/// Explores interleavings of cooperative threads.
///
/// At each scheduling point the scheduler picks one runnable thread using a
/// seeded RNG. Different seeds therefore explore different interleavings, and a
/// particular interleaving is reproducible from its seed.
class InterleavingScheduler {
 public:
  explicit InterleavingScheduler(std::uint64_t seed) : rng_(seed) {}

  void spawn(Task task) {
    tasks_.push_back(std::move(task));
    finished_.push_back(false);
  }

  /// Run until every thread has finished, recording the chosen schedule.
  ///
  /// Execution stops early if `max_steps()` is reached (for example because a
  /// thread never terminates); check budget_exhausted() to detect that.
  void run() {
    schedule_.clear();
    budget_exhausted_ = false;
    std::size_t executed = 0;
    while (true) {
      const int index = pick_runnable();
      if (index < 0) {
        break;
      }
      if (executed >= max_steps_) {
        budget_exhausted_ = true;
        break;
      }
      schedule_.push_back(index);
      step(index);
      ++executed;
    }
  }

  /// Run a fixed schedule of thread choices. If a scheduled choice is not
  /// runnable the scheduler falls back to the first runnable thread, so a
  /// schedule that is a valid prefix replays deterministically.
  void run_with_schedule(const std::vector<int>& schedule) {
    schedule_.clear();
    budget_exhausted_ = false;
    std::size_t step_index = 0;
    std::size_t executed = 0;
    while (true) {
      int index = -1;
      if (step_index < schedule.size()) {
        const int candidate = schedule[step_index];
        if (candidate >= 0 && candidate < static_cast<int>(tasks_.size()) &&
            !finished_[static_cast<std::size_t>(candidate)]) {
          index = candidate;
        }
      }
      if (index < 0) {
        index = first_runnable();
      }
      if (index < 0) {
        break;
      }
      if (executed >= max_steps_) {
        budget_exhausted_ = true;
        break;
      }
      schedule_.push_back(index);
      step(index);
      ++step_index;
      ++executed;
    }
  }

  /// The sequence of thread indices chosen during the last run.
  const std::vector<int>& schedule() const { return schedule_; }

  std::size_t thread_count() const { return tasks_.size(); }
  std::size_t steps() const { return steps_; }

  /// Maximum number of steps a single run may execute before it gives up.
  std::size_t max_steps() const { return max_steps_; }
  void set_max_steps(std::size_t value) { max_steps_ = value; }

  /// True when the last run stopped because the step budget was reached.
  bool budget_exhausted() const { return budget_exhausted_; }

 private:
  void step(int index) {
    auto handle = tasks_[static_cast<std::size_t>(index)].handle();
    handle.resume();
    ++steps_;
    if (handle.done()) {
      finished_[static_cast<std::size_t>(index)] = true;
    }
  }

  int first_runnable() const {
    for (std::size_t i = 0; i < tasks_.size(); ++i) {
      if (!finished_[i]) {
        return static_cast<int>(i);
      }
    }
    return -1;
  }

  int pick_runnable() {
    std::vector<int> runnable;
    for (std::size_t i = 0; i < tasks_.size(); ++i) {
      if (!finished_[i]) {
        runnable.push_back(static_cast<int>(i));
      }
    }
    if (runnable.empty()) {
      return -1;
    }
    return runnable[rng_.uniform(runnable.size())];
  }

  std::vector<Task> tasks_;
  std::vector<bool> finished_;
  std::vector<int> schedule_;
  Rng rng_;
  std::size_t steps_ = 0;
  std::size_t max_steps_ = 100000000;  // guard against non-terminating threads
  bool budget_exhausted_ = false;
};

}  // namespace aftershock
