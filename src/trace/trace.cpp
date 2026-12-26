#include "aftershock/trace/trace.hpp"

#include <cstdlib>
#include <fstream>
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

namespace {

/// Escape characters that would break the line/tab-delimited format.
std::string escape_field(const std::string& in) {
  std::string out;
  out.reserve(in.size());
  for (const char c : in) {
    switch (c) {
      case '\\':
        out += "\\\\";
        break;
      case '\t':
        out += "\\t";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      default:
        out += c;
        break;
    }
  }
  return out;
}

/// Inverse of escape_field.
std::string unescape_field(const std::string& in) {
  std::string out;
  out.reserve(in.size());
  for (std::size_t i = 0; i < in.size(); ++i) {
    if (in[i] == '\\' && i + 1 < in.size()) {
      switch (in[i + 1]) {
        case '\\':
          out += '\\';
          ++i;
          break;
        case 't':
          out += '\t';
          ++i;
          break;
        case 'n':
          out += '\n';
          ++i;
          break;
        case 'r':
          out += '\r';
          ++i;
          break;
        default:
          out += in[i];
          break;
      }
    } else {
      out += in[i];
    }
  }
  return out;
}

}  // namespace

std::string Trace::to_tsv() const {
  std::ostringstream os;
  os << "# aftershock-trace v1\n";
  os << "scenario\t" << escape_field(scenario_) << "\n";
  os << "seed\t" << seed_ << "\n";
  for (const TraceEntry& e : entries_) {
    os << e.time << '\t' << e.seq << '\t' << to_string(e.kind) << '\t' << e.op << '\t' << e.buffer
       << '\t' << e.payload << '\t' << escape_field(e.detail) << '\n';
  }
  return os.str();
}

Trace Trace::from_tsv(const std::string& text) {
  Trace trace;
  std::istringstream input(text);
  std::string line;
  while (std::getline(input, line)) {
    if (line.empty() || line[0] == '#') {
      continue;
    }
    std::istringstream fields(line);
    std::string first;
    std::getline(fields, first, '\t');
    if (first == "scenario") {
      std::getline(fields, trace.scenario_);
      trace.scenario_ = unescape_field(trace.scenario_);
      continue;
    }
    if (first == "seed") {
      std::string value;
      std::getline(fields, value, '\t');
      trace.seed_ = std::strtoull(value.c_str(), nullptr, 10);
      continue;
    }

    TraceEntry entry;
    entry.time = std::strtoull(first.c_str(), nullptr, 10);
    std::string seq;
    std::string kind;
    std::string op;
    std::string buffer;
    std::string payload;
    std::string detail;
    std::getline(fields, seq, '\t');
    std::getline(fields, kind, '\t');
    std::getline(fields, op, '\t');
    std::getline(fields, buffer, '\t');
    std::getline(fields, payload, '\t');
    std::getline(fields, detail);
    entry.seq = std::strtoull(seq.c_str(), nullptr, 10);
    entry.kind = event_kind_from_string(kind);
    entry.op = std::strtoull(op.c_str(), nullptr, 10);
    entry.buffer = std::strtoull(buffer.c_str(), nullptr, 10);
    entry.payload = static_cast<std::int64_t>(std::strtoll(payload.c_str(), nullptr, 10));
    entry.detail = unescape_field(detail);
    trace.entries_.push_back(std::move(entry));
  }
  return trace;
}

bool Trace::save(const std::string& path) const {
  std::ofstream out(path, std::ios::binary);
  if (!out) {
    return false;
  }
  out << to_tsv();
  return static_cast<bool>(out);
}

Trace Trace::load(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    return Trace{};
  }
  std::ostringstream buffer;
  buffer << in.rdbuf();
  return from_tsv(buffer.str());
}

}  // namespace aftershock
