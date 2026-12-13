#include "aftershock/trace/trace.hpp"

#include <sstream>

namespace aftershock {

void Trace::record(VirtualTime time, EventSeq seq, EventKind kind, OperationId op, BufferId buffer,
                   std::int64_t payload, std::string detail) {
  TraceEntry entry;
  entry.time = time;
  entry.seq = seq;
  entry.kind = kind;
  entry.op = op;
  entry.buffer = buffer;
  entry.payload = payload;
  entry.detail = std::move(detail);
  entries_.push_back(std::move(entry));
}

std::string Trace::dump() const {
  std::ostringstream os;
  os << "# scenario=" << scenario_ << " seed=" << seed_ << " events=" << entries_.size() << "\n";
  for (const TraceEntry& e : entries_) {
    os << "[t=" << e.time << " seq=" << e.seq << "] " << to_string(e.kind);
    if (e.op != kInvalidOperationId) {
      os << " op#" << e.op;
    }
    if (e.buffer != kInvalidBufferId) {
      os << " buf#" << e.buffer;
    }
    if (e.payload != 0) {
      os << " payload=" << e.payload;
    }
    if (!e.detail.empty()) {
      os << " " << e.detail;
    }
    os << "\n";
  }
  return os.str();
}

}  // namespace aftershock
