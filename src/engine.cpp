#include "aftershock/engine.hpp"

#include <utility>

namespace aftershock {

Engine::Engine(std::string scenario, std::uint64_t seed, BackendFactory factory, EngineConfig config)
    : scheduler_(seed),
      backend_(factory(scheduler_)),
      config_(config),
      trace_(std::move(scenario), seed) {}

void Engine::record(EventKind kind, OperationId op, BufferId buffer, std::int64_t payload,
                    std::string detail) {
  trace_.record(scheduler_.now(), trace_seq_++, kind, op, buffer, payload, std::move(detail));
}

BufferId Engine::allocate_buffer() {
  const BufferId id = next_buffer_id_++;
  BufferRecord rec;
  rec.id = id;
  rec.state = ResourceState::Allocated;
  rec.alloc_time = scheduler_.now();
  buffers_.emplace(id, rec);
  record(EventKind::Alloc, kInvalidOperationId, id, 0, "buffer allocated");
  return id;
}

OperationId Engine::submit(OpKind kind, BufferId buffer) {
  const OperationId id = next_op_id_++;
  auto bit = buffers_.find(buffer);
  const bool valid_buffer = bit != buffers_.end() && bit->second.state == ResourceState::Allocated;
  if (bit == buffers_.end()) {
    verifier_.invalid_buffer(scheduler_.now(), id, buffer, "submit against an unknown buffer");
  } else if (bit->second.state == ResourceState::Released) {
    verifier_.invalid_buffer(scheduler_.now(), id, buffer, "submit against an already-released buffer");
  }
  auto it = ops_.emplace(id, Operation(id, kind, buffer)).first;
  Operation& op = it->second;
  if (valid_buffer) {
    ops_by_buffer_[buffer].push_back(id);
  }
  op.mark_submitted(scheduler_.now());
  ++submitted_count_;
  record(EventKind::Submit, id, buffer, 0, "submitted");
  backend_->submit(op, *this);
  return id;
}

void Engine::request_cancel(OperationId op) {
  auto it = ops_.find(op);
  if (it == ops_.end()) {
    return;
  }
  Operation& o = it->second;
  if (is_terminal_outcome(o.state()) || is_retired(o.state())) {
    verifier_.cancel_after_terminal(scheduler_.now(), op, o.state());
    return;
  }
  if (o.state() == OpState::Cancelling) {
    return;
  }
  if (!o.request_cancel(scheduler_.now())) {
    verifier_.illegal_transition(scheduler_.now(), op, o.state(), OpState::Cancelling);
    return;
  }
  record(EventKind::CancelRequest, op, o.buffer(), 0, "cancellation requested");
  backend_->request_cancel(o, *this);
}

void Engine::release_buffer(BufferId buffer) {
  auto it = buffers_.find(buffer);
  if (it == buffers_.end()) {
    verifier_.invalid_buffer(scheduler_.now(), kInvalidOperationId, buffer,
                             "release of an unknown buffer");
    return;
  }
  BufferRecord& rec = it->second;
  if (rec.state == ResourceState::Released) {
    verifier_.invalid_buffer(scheduler_.now(), kInvalidOperationId, buffer,
                             "double release of a buffer");
    return;
  }
  rec.state = ResourceState::Released;
  rec.release_time = scheduler_.now();
  record(EventKind::Release, kInvalidOperationId, buffer, 0, "buffer released");
  auto obit = ops_by_buffer_.find(buffer);
  if (obit != ops_by_buffer_.end()) {
    for (const OperationId oid : obit->second) {
      auto oit = ops_.find(oid);
      if (oit == ops_.end()) {
        continue;
      }
      const Operation& o = oit->second;
      if (!is_terminal_outcome(o.state()) && !is_retired(o.state())) {
        verifier_.premature_release(scheduler_.now(), oid, buffer);
      }
    }
  }
}

void Engine::request_cancel_at(OperationId op, VirtualTime at) {
  scheduler_.schedule_at(at, EventKind::CancelRequest, op, kInvalidBufferId, 0,
                         [this, op] { request_cancel(op); });
}

void Engine::release_buffer_at(BufferId buffer, VirtualTime at) {
  scheduler_.schedule_at(at, EventKind::Release, kInvalidOperationId, buffer, 0,
                         [this, buffer] { release_buffer(buffer); });
}

void Engine::run() { scheduler_.run_until_idle(); }

void Engine::schedule_retire(OperationId op, VirtualTime at) {
  scheduler_.schedule_at(at, EventKind::Retire, op, kInvalidBufferId, 0, [this, op] {
    auto it = ops_.find(op);
    if (it == ops_.end()) {
      return;
    }
    Operation& o = it->second;
    if (o.retire(scheduler_.now())) {
      record(EventKind::Retire, op, o.buffer(), 0, "retired");
    }
  });
}

void Engine::on_started(OperationId op) {
  auto it = ops_.find(op);
  if (it == ops_.end()) {
    verifier_.unknown_operation(scheduler_.now(), op, "start");
    return;
  }
  Operation& o = it->second;
  if (is_retired(o.state())) {
    verifier_.use_after_retire(scheduler_.now(), op);
    return;
  }
  if (o.state() == OpState::Submitted) {
    o.mark_running(scheduler_.now());
    record(EventKind::Start, op, o.buffer(), 0, "running");
  } else {
    record(EventKind::Start, op, o.buffer(), 0,
           std::string("start ignored (state ") + std::string(to_string(o.state())) + ")");
  }
}

void Engine::on_completion(OperationId op, CompletionInfo info) {
  auto it = ops_.find(op);
  if (it == ops_.end()) {
    verifier_.unknown_operation(scheduler_.now(), op, "completion");
    return;
  }
  Operation& o = it->second;
  if (is_retired(o.state())) {
    verifier_.use_after_retire(scheduler_.now(), op);
    return;
  }
  if (is_terminal_outcome(o.state())) {
    verifier_.double_completion(scheduler_.now(), op, o.state());
    auto bit = buffers_.find(o.buffer());
    if (bit != buffers_.end() && bit->second.state == ResourceState::Released) {
      verifier_.completion_after_release(scheduler_.now(), op, o.buffer());
    }
    record(EventKind::Completion, op, o.buffer(), info.result, "late completion");
    return;
  }
  const OpState target = info.failed ? OpState::Failed : OpState::Completed;
  const bool ok = info.failed ? o.mark_failed(scheduler_.now(), info.result)
                              : o.mark_completed(scheduler_.now(), info);
  if (!ok) {
    verifier_.illegal_transition(scheduler_.now(), op, o.state(), target);
    return;
  }
  ++terminal_count_;
  record(EventKind::Completion, op, o.buffer(), info.result, info.failed ? "failed" : "completed");
  // A completion touching a buffer that was already released is a
  // use-after-free risk even when the operation had not yet reached a terminal
  // state (e.g. a premature release followed by a normal completion).
  auto bit = buffers_.find(o.buffer());
  if (bit != buffers_.end() && bit->second.state == ResourceState::Released) {
    verifier_.completion_after_release(scheduler_.now(), op, o.buffer());
  }
  schedule_retire(op, scheduler_.now() + config_.retire_latency);
}

void Engine::on_cancel_effective(OperationId op) {
  auto it = ops_.find(op);
  if (it == ops_.end()) {
    verifier_.unknown_operation(scheduler_.now(), op, "cancel");
    return;
  }
  Operation& o = it->second;
  if (is_retired(o.state())) {
    // Cancellation is advisory: a late cancellation resolution for an already
    // reclaimed operation is harmless and is not a violation.
    record(EventKind::CancelTakeEffect, op, o.buffer(), 0, "cancel effective after retire (benign)");
    return;
  }
  if (o.state() == OpState::Cancelling) {
    o.mark_cancelled(scheduler_.now());
    ++terminal_count_;
    record(EventKind::CancelTakeEffect, op, o.buffer(), 0, "cancelled");
    schedule_retire(op, scheduler_.now() + config_.retire_latency);
  } else if (is_terminal_outcome(o.state())) {
    record(EventKind::CancelTakeEffect, op, o.buffer(), 0, "cancel effective after terminal (benign)");
  } else {
    record(EventKind::CancelTakeEffect, op, o.buffer(), 0, "cancel effective without request");
  }
}

void Engine::shutdown() { shutdown_at(scheduler_.now()); }

void Engine::shutdown_at(VirtualTime at) {
  scheduler_.schedule_at(at, EventKind::Shutdown, kInvalidOperationId, kInvalidBufferId, 0, [this] {
                           if (shutdown_done_) {
                             return;
                           }
                           shutdown_done_ = true;
                           record(EventKind::Shutdown, kInvalidOperationId, kInvalidBufferId, 0,
                                  "shutdown");
                           for (const auto& [oid, o] : ops_) {
                             if (!is_terminal_outcome(o.state()) && !is_retired(o.state())) {
                               verifier_.never_terminal(scheduler_.now(), oid, o.state());
                             }
                           }
                           for (const auto& [bid, rec] : buffers_) {
                             if (rec.state == ResourceState::Allocated) {
                               verifier_.resource_leak(scheduler_.now(), bid);
                             }
                           }
                           if (submitted_count_ != terminal_count_) {
                             verifier_.add(ViolationKind::CompletionAccounting, scheduler_.now(),
                                           kInvalidOperationId, kInvalidBufferId,
                                           "submitted=" + std::to_string(submitted_count_) +
                                               " terminal=" + std::to_string(terminal_count_));
                           }
                         });
}

}  // namespace aftershock
