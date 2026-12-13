#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "aftershock/concurrency.hpp"
#include "aftershock/registry.hpp"
#include "aftershock/report.hpp"
#include "aftershock/scenarios.hpp"

namespace {

using aftershock::RunResult;

void usage() {
  std::cout << "Aftershock - adversarial async I/O testing framework\n\n"
               "Usage:\n"
               "  aftershock-cli list\n"
               "  aftershock-cli backends\n"
               "  aftershock-cli run <scenario> [--seed N] [--adversarial] [--trace] [--save-trace FILE]\n"
               "  aftershock-cli replay <scenario> --seed N [--adversarial] [--trace] [--save-trace FILE]\n"
               "  aftershock-cli report <scenario> --seed N\n"
               "  aftershock-cli explore <scenario> [--seeds N] [--adversarial]\n"
               "  aftershock-cli races [--seeds N] [--threads N]\n"
               "  aftershock-cli minimize [--seeds N] [--threads N]\n"
               "  aftershock-cli por [--threads N]\n\n"
               "Run 'aftershock-cli list' to see the registered scenarios.\n";
}

RunResult run_by_name(const std::string& name, std::uint64_t seed, bool adversarial) {
  const aftershock::ScenarioInfo* info = aftershock::default_scenarios().find(name);
  if (info == nullptr) {
    std::cerr << "unknown scenario: " << name << "\n";
    std::exit(2);
  }
  return info->run(seed, adversarial);
}

struct Options {
  std::string command;
  std::string scenario;
  std::string save_trace;
  std::uint64_t seed = 1;
  std::uint64_t seeds = 100;
  int threads = 2;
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
    } else if (a == "--threads" && i + 1 < args.size()) {
      opts.threads = static_cast<int>(std::strtol(args[++i].c_str(), nullptr, 10));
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

  if (opts.command == "list") {
    const aftershock::ScenarioRegistry& registry = aftershock::default_scenarios();
    for (const std::string& name : registry.names()) {
      const aftershock::ScenarioInfo* info = registry.find(name);
      std::cout << "  " << name;
      if (info != nullptr) {
        std::cout << "  " << info->description;
      }
      std::cout << "\n";
    }
    return 0;
  }

  if (opts.command == "backends") {
    for (const std::string& name : aftershock::default_backends().names()) {
      std::cout << "  " << name << "\n";
    }
    return 0;
  }

  const bool needs_scenario = opts.command == "run" || opts.command == "replay" ||
                              opts.command == "report" || opts.command == "explore";
  if (needs_scenario && opts.scenario.empty()) {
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

  if (opts.command == "races") {
    const aftershock::RaceExploration report =
        aftershock::explore_lost_update(1, opts.seeds, opts.threads);
    std::cout << "explored " << report.explored << " interleavings of " << opts.threads
              << " threads; " << report.failed << " lost an update\n";
    if (report.found) {
      std::cout << "first failing seed: " << report.first_failing_seed
                << " (final=" << report.example.final_value
                << " expected=" << report.example.expected << ")\n";
    }
    return report.found ? 1 : 0;
  }

  if (opts.command == "minimize") {
    const aftershock::RaceExploration report =
        aftershock::explore_lost_update(1, opts.seeds, opts.threads);
    if (!report.found) {
      std::cout << "no race found in " << report.explored << " interleavings\n";
      return 0;
    }
    const std::vector<int> minimal =
        aftershock::minimize_schedule(report.example.schedule, opts.threads);
    const aftershock::RaceResult replay =
        aftershock::run_lost_update_schedule(minimal, opts.threads);
    std::cout << "first failing seed: " << report.first_failing_seed << "\n";
    std::cout << "full schedule (" << report.example.schedule.size() << " steps):";
    for (const int choice : report.example.schedule) {
      std::cout << ' ' << choice;
    }
    std::cout << "\n";
    std::cout << "minimal decision prefix (" << minimal.size() << "):";
    for (const int choice : minimal) {
      std::cout << ' ' << choice;
    }
    std::cout << "\n";
    std::cout << "effective schedule (" << replay.schedule.size() << " steps):";
    for (const int choice : replay.schedule) {
      std::cout << ' ' << choice;
    }
    std::cout << "\n";
    std::cout << "replay final=" << replay.final_value << " expected=" << replay.expected
              << (replay.race_found() ? " (race reproduced)\n" : " (no race)\n");
    return replay.race_found() ? 1 : 0;
  }

  if (opts.command == "por") {
    const aftershock::PorStats full =
        aftershock::explore_lost_update_systematic(opts.threads, /*memoize=*/false);
    const aftershock::PorStats reduced =
        aftershock::explore_lost_update_systematic(opts.threads, /*memoize=*/true);
    std::cout << "threads=" << opts.threads << "\n";
    std::cout << "all interleavings: states=" << full.states_unique
              << " executions=" << full.executions << " violations=" << full.violations << "\n";
    std::cout << "state-memoised:    states=" << reduced.states_unique
              << " executions=" << reduced.executions << " violations=" << reduced.violations
              << " pruned=" << reduced.pruned_states << "\n";
    return reduced.violations > 0 ? 1 : 0;
  }

  std::cerr << "unknown command: " << opts.command << "\n";
  usage();
  return 2;
}
