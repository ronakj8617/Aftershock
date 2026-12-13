#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "aftershock/report.hpp"
#include "aftershock/scenarios.hpp"

namespace {

using aftershock::RunResult;

void usage() {
  std::cout << "Aftershock - adversarial async I/O testing framework\n\n"
               "Usage:\n"
               "  aftershock-cli run <scenario> [--seed N] [--adversarial] [--trace] [--save-trace FILE]\n"
               "  aftershock-cli replay <scenario> --seed N [--adversarial] [--trace] [--save-trace FILE]\n"
               "  aftershock-cli report <scenario> --seed N\n"
               "  aftershock-cli explore <scenario> [--seeds N] [--adversarial]\n\n"
               "Scenarios:\n"
               "  cancel-race         cancellation/completion race (expected to fail)\n"
               "  completion-first    cancellation loses the race (expected to pass)\n"
               "  premature-release   buffer released while in flight (expected to fail)\n"
               "  leak-and-stall      shutdown with a stalled op and leaked buffer\n"
               "  fault-injection     burst load with delays, failures and shutdown\n";
}

RunResult run_by_name(const std::string& name, std::uint64_t seed, bool adversarial) {
  if (name == "cancel-race") {
    return aftershock::run_cancel_race(seed, adversarial);
  }
  if (name == "completion-first") {
    return aftershock::run_completion_first(seed);
  }
  if (name == "premature-release") {
    return aftershock::run_premature_release(seed);
  }
  if (name == "leak-and-stall") {
    return aftershock::run_leak_and_stall(seed);
  }
  if (name == "fault-injection") {
    return aftershock::run_fault_injection(seed);
  }
  std::cerr << "unknown scenario: " << name << "\n";
  std::exit(2);
}

struct Options {
  std::string command;
  std::string scenario;
  std::string save_trace;
  std::uint64_t seed = 1;
  std::uint64_t seeds = 100;
  bool adversarial = false;
  bool trace = false;
};

Options parse(int argc, char** argv) {
  Options opts;
  std::vector<std::string> args(argv + 1, argv + argc);
  if (!args.empty()) {
    opts.command = args[0];
  }
  for (std::size_t i = 1; i < args.size(); ++i) {
    const std::string& a = args[i];
    if (a == "--seed" && i + 1 < args.size()) {
      opts.seed = std::strtoull(args[++i].c_str(), nullptr, 10);
    } else if (a == "--seeds" && i + 1 < args.size()) {
      opts.seeds = std::strtoull(args[++i].c_str(), nullptr, 10);
    } else if (a == "--adversarial") {
      opts.adversarial = true;
    } else if (a == "--trace") {
      opts.trace = true;
    } else if (a == "--save-trace" && i + 1 < args.size()) {
      opts.save_trace = args[++i];
    } else if (opts.scenario.empty()) {
      opts.scenario = a;
    }
  }
  return opts;
}

int report(const RunResult& result, bool show_trace) {
  std::cout << "scenario=" << result.scenario << " seed=" << result.seed << "\n";
  if (show_trace) {
    std::cout << result.trace.dump();
  }
  if (result.failed()) {
    std::cout << result.verifier.report();
    std::cout << "RESULT: FAIL\n";
    return 1;
  }
  std::cout << "RESULT: PASS\n";
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  const Options opts = parse(argc, argv);

  if (opts.command.empty() || opts.command == "help" || opts.command == "--help") {
    usage();
    return 0;
  }

  if (opts.scenario.empty()) {
    std::cerr << "error: no scenario given\n";
    usage();
    return 2;
  }

  if (opts.command == "run" || opts.command == "replay") {
    const RunResult result = run_by_name(opts.scenario, opts.seed, opts.adversarial);
    if (!opts.save_trace.empty()) {
      if (result.trace.save(opts.save_trace)) {
        std::cout << "trace written to " << opts.save_trace << "\n";
      } else {
        std::cerr << "failed to write trace to " << opts.save_trace << "\n";
      }
    }
    return report(result, opts.trace);
  }

  if (opts.command == "report") {
    const RunResult result = run_by_name(opts.scenario, opts.seed, opts.adversarial);
    if (!result.failed()) {
      std::cout << "scenario=" << result.scenario << " seed=" << result.seed
                << " RESULT: PASS (no failure to report)\n";
      return 0;
    }
    std::cout << aftershock::to_string(aftershock::make_failure_report(result));
    return 1;
  }

  if (opts.command == "explore") {
    std::uint64_t failures = 0;
    for (std::uint64_t seed = 1; seed <= opts.seeds; ++seed) {
      const RunResult result = run_by_name(opts.scenario, seed, opts.adversarial);
      if (result.failed()) {
        ++failures;
        if (failures == 1) {
          std::cout << "first failing seed: " << seed << "\n";
          std::cout << result.verifier.report();
        }
      }
    }
    std::cout << "explored " << opts.seeds << " seeds, " << failures << " failing\n";
    return failures == 0 ? 0 : 1;
  }

  std::cerr << "unknown command: " << opts.command << "\n";
  usage();
  return 2;
}
