#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "aftershock/sim/event.hpp"
#include "aftershock/sim/rng.hpp"

namespace aftershock {

/// A unit of work placed on the virtual timeline.
struct ScheduledTask {
  VirtualTime time = 0;
  EventSeq seq = 0;
  EventKind kind = EventKind::Custom;
  OperationId op = kInvalidOperationId;
  BufferId buffer = kInvalidBufferId;
  std::int64_t payload = 0;
  std::function<void()> fn;
};

/// Orders tasks by (time, seq), forming a min-heap.
struct ScheduledTaskCompare {
  bool operator()(const ScheduledTask& a, const ScheduledTask& b) const {
    if (a.time != b.time) {
      return a.time > b.time;
    }
    return a.seq > b.seq;
  }
};

/// A deterministic, single-threaded virtual-time scheduler.
///
/// All ordering is derived from (time, seq); there is no reliance on the wall
/// clock or on thread scheduling. This is what makes a failing schedule
/// reproducible from its seed.
class Scheduler {
 public:
  using Observer = std::function<void(const ScheduledTask&)>;

  explicit Scheduler(std::uint64_t seed) : rng_(seed), seed_(seed) {}

  /// Schedule a task at an absolute virtual time. Returns the assigned seq.
  ///
  /// Virtual time is monotonic: a time earlier than the current time is folded
  /// into the present so the clock never moves backwards.
  EventSeq schedule_at(VirtualTime time, EventKind kind, OperationId op, BufferId buffer,
                       std::int64_t payload, std::function<void()> fn);

  /// Run every scheduled task in order until the queue is empty.
  void run_until_idle();

  /// Reserve capacity for at least `n` pending tasks, avoiding repeated
  /// reallocation when the number of events is known ahead of time.
  void reserve(std::size_t n) { heap_.reserve(n); }

  /// Run at most one task. Returns false when the queue is empty.
  bool run_next();

  VirtualTime now() const { return now_; }
  bool empty() const { return heap_.empty(); }
  std::size_t pending() const { return heap_.size(); }

  Rng& rng() { return rng_; }
  std::uint64_t seed() const { return seed_; }
  EventSeq next_seq() const { return next_seq_; }

  void set_observer(Observer observer) { observer_ = std::move(observer); }

 private:
  std::vector<ScheduledTask> heap_;
  VirtualTime now_ = 0;
  EventSeq next_seq_ = 0;
  Rng rng_;
  std::uint64_t seed_;
  Observer observer_;
};

}  // namespace aftershock
