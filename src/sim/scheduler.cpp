#include "aftershock/sim/scheduler.hpp"

#include <utility>

namespace aftershock {

EventSeq Scheduler::schedule_at(VirtualTime time, EventKind kind, OperationId op, BufferId buffer,
                                std::int64_t payload, std::function<void()> fn) {
  ScheduledTask task;
  task.time = time;
  task.seq = next_seq_++;
  task.kind = kind;
  task.op = op;
  task.buffer = buffer;
  task.payload = payload;
  task.fn = std::move(fn);
  const EventSeq seq = task.seq;
  queue_.push(std::move(task));
  return seq;
}

bool Scheduler::run_next() {
  if (queue_.empty()) {
    return false;
  }
  ScheduledTask task = queue_.top();
  queue_.pop();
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
