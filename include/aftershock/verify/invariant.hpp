#pragma once

#include <cstdint>
#include <string_view>

namespace aftershock {

/// Categories of correctness violation Aftershock can detect.
///
/// See docs/limitations.md: these are state-machine / lifetime invariants that
/// the framework can *prove* from the modelled event stream. They are not a
/// replacement for AddressSanitizer or ThreadSanitizer, which detect real
/// memory and data-race errors in native code.
enum class ViolationKind : std::uint8_t {
  IllegalTransition,       ///< A transition not permitted by the state machine.
  DoubleCompletion,        ///< A completion delivered to an already-terminal op.
  CompletionAfterRelease,  ///< Completion arrived after its buffer was released.
  PrematureRelease,        ///< Buffer released while the op could still complete.
  ResourceLeak,            ///< Buffer allocated but never released at shutdown.
  NeverTerminal,           ///< Operation never reached a terminal outcome.
  CompletionAccounting,    ///< Completion count does not match submission count.
  UseAfterRetire,          ///< An event referenced an already-retired operation.
  CancelAfterTerminal,     ///< Cancellation requested after a terminal outcome.
  UnknownOperation,        ///< An event referenced an operation the engine never submitted.
  InvalidBuffer,           ///< A buffer was used before allocation or after release.
};

constexpr std::string_view to_string(ViolationKind kind) {
  switch (kind) {
    case ViolationKind::IllegalTransition:
      return "IllegalTransition";
    case ViolationKind::DoubleCompletion:
      return "DoubleCompletion";
    case ViolationKind::CompletionAfterRelease:
      return "CompletionAfterRelease";
    case ViolationKind::PrematureRelease:
      return "PrematureRelease";
    case ViolationKind::ResourceLeak:
      return "ResourceLeak";
    case ViolationKind::NeverTerminal:
      return "NeverTerminal";
    case ViolationKind::CompletionAccounting:
      return "CompletionAccounting";
    case ViolationKind::UseAfterRetire:
      return "UseAfterRetire";
    case ViolationKind::CancelAfterTerminal:
      return "CancelAfterTerminal";
    case ViolationKind::UnknownOperation:
      return "UnknownOperation";
    case ViolationKind::InvalidBuffer:
      return "InvalidBuffer";
  }
  return "Unknown";
}

}  // namespace aftershock
