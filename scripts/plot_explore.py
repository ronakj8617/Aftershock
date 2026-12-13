#!/usr/bin/env python3
"""Plot the fraction of failing schedules across a range of seeds.

Usage:
    python scripts/plot_explore.py --scenario cancel-race --seeds 200 \
        --cli build/release/aftershock-cli --out explore.png

The script drives the Aftershock CLI (the core engine stays in C++) and plots
the result. It is intentionally thin: orchestration and plotting only.
"""

from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path


def run_seed(cli: str, scenario: str, seed: int, adversarial: bool) -> bool:
    cmd = [cli, "run", scenario, "--seed", str(seed)]
    if adversarial:
        cmd.append("--adversarial")
    result = subprocess.run(cmd, capture_output=True, text=True)
    return result.returncode != 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", default="build/release/aftershock-cli")
    parser.add_argument("--scenario", default="cancel-race")
    parser.add_argument("--seeds", type=int, default=200)
    parser.add_argument("--adversarial", action="store_true")
    parser.add_argument("--out", default="explore.png")
    args = parser.parse_args()

    if not Path(args.cli).exists():
        print(f"CLI not found: {args.cli}", file=sys.stderr)
        return 2

    failures = [run_seed(args.cli, args.scenario, s, args.adversarial) for s in range(1, args.seeds + 1)]
    total = len(failures)
    failed = sum(failures)
    print(f"{args.scenario}: {failed}/{total} seeds failed")

    try:
        import matplotlib.pyplot as plt
    except ImportError:
        print("matplotlib not installed; skipping plot", file=sys.stderr)
        return 0

    fig, ax = plt.subplots(figsize=(10, 3))
    ax.bar(range(1, total + 1), [1 if f else 0 for f in failures], width=1.0)
    ax.set_xlabel("seed")
    ax.set_ylabel("failed")
    ax.set_title(f"{args.scenario}: failing schedules per seed ({failed}/{total})")
    fig.tight_layout()
    fig.savefig(args.out, dpi=150)
    print(f"wrote {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
