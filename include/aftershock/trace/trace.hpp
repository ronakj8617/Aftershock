#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "aftershock/core/ids.hpp"
#include "aftershock/sim/event.hpp"

namespace aftershock {

/// One structured record in an execution trace.
struct TraceEntry {
  VirtualTime time = 0;
  EventSeq seq = 0;
  EventKind kind = EventKind::Custom;
  OperationId op = kInvalidOperationId;
  BufferId buffer = kInvalidBufferId;
  std::int64_t payload = 0;
  std::string detail;
};

/// A complete, ordered record of one execution.
///
/// The trace is the artifact that makes a failure reproducible and explainable:
/// it captures the seed, the schedule, and every state transition.
class Trace {
 public:
  Trace() = default;
  Trace(std::string scenario, std::uint64_t seed) : scenario_(std::move(scenario)), seed_(seed) {}

  void record(const TraceEntry& entry) { entries_.push_back(entry); }

  void record(VirtualTime time, EventSeq seq, EventKind kind, OperationId op, BufferId buffer,
              std::int64_t payload, std::string detail);

  const std::string& scenario() const { return scenario_; }
  std::uint64_t seed() const { return seed_; }
  const std::vector<TraceEntry>& entries() const { return entries_; }
  std::size_t size() const { return entries_.size(); }

  /// Render the trace as a newline-delimited textual report.
  std::string dump() const;

 private:
  std::string scenario_;
  std::uint64_t seed_ = 0;
  std::vector<TraceEntry> entries_;
};

}  // namespace aftershock
