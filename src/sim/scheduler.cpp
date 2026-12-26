#include "aftershock/sim/scheduler.hpp"

#include <algorithm>
#include <utility>

namespace aftershock {

EventSeq Scheduler::schedule_at(VirtualTime time, EventKind kind, OperationId op, BufferId buffer,
                                std::int64_t payload, std::function<void()> fn) {
  // Virtual time is monotonic: an event scheduled in the "past" is folded into
  // the present so the clock never moves backwards (which would break timestamp
  // and trace ordering).
  if (time < now_) {
    time = now_;
  }
  ScheduledTask task;
  task.time = time;
  task.seq = next_seq_++;
  task.kind = kind;
  task.op = op;
  task.buffer = buffer;
  task.payload = payload;
  task.fn = std::move(fn);
  const EventSeq seq = task.seq;
  heap_.push_back(std::move(task));
  std::push_heap(heap_.begin(), heap_.end(), ScheduledTaskCompare{});
  return seq;
}

bool Scheduler::run_next() {
  if (heap_.empty()) {
    return false;
  }
  std::pop_heap(heap_.begin(), heap_.end(), ScheduledTaskCompare{});
  ScheduledTask task = std::move(heap_.back());
  heap_.pop_back();
  now_ = task.time;
  if (observer_) {
    observer_(task);
  }
  if (task.fn) {
    task.fn();
  }
  return true;
}

void Scheduler::run_until_idle() {
  while (run_next()) {
  }
}

}  // namespace aftershock
