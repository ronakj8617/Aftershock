#pragma once

#include <cstdint>

namespace aftershock {

/// A small, fast, fully deterministic pseudo-random generator (splitmix64).
///
/// Determinism is the whole point: the same seed must produce the same
/// sequence on every platform and every run, so that a discovered failure can
/// be reproduced exactly.
class Rng {
 public:
  explicit Rng(std::uint64_t seed) : state_(seed) {}

  std::uint64_t next_u64() {
    std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
  }

  /// Uniform integer in [0, bound). Returns 0 when bound == 0.
  ///
  /// Uses rejection sampling so the result is unbiased (a plain `% bound` is
  /// biased whenever bound does not divide 2^64). Still fully deterministic.
  std::uint64_t uniform(std::uint64_t bound) {
    if (bound == 0) {
      return 0;
    }
    const std::uint64_t threshold = (0u - bound) % bound;  // 2^64 % bound
    while (true) {
      const std::uint64_t value = next_u64();
      if (value >= threshold) {
        return value % bound;
      }
    }
  }

  /// Uniform integer in [lo, hi] inclusive.
  std::uint64_t uniform_range(std::uint64_t lo, std::uint64_t hi) {
    if (hi <= lo) {
      return lo;
    }
    const std::uint64_t span = hi - lo;
    if (span == UINT64_MAX) {
      // The range covers the entire 64-bit space (lo == 0, hi == UINT64_MAX),
      // where span + 1 would wrap to 0.
      return next_u64();
    }
    return lo + uniform(span + 1);
  }

  /// Uniform double in [0, 1).
  double uniform_real() { return static_cast<double>(next_u64() >> 11) * (1.0 / 9007199254740992.0); }

  std::uint64_t state() const { return state_; }

 private:
  std::uint64_t state_;
};

}  // namespace aftershock
