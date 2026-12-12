#!/usr/bin/env python3
"""
run_bench.py -- Reproducible end-to-end benchmark for risk_scorer.

For each dataset size it generates a deterministic CSV (fixed seed) with
generate_data.py, runs the scorer N times, and reports the median of:

  * pass 1 throughput (read + parse + build baselines)
  * pass 2 throughput (read + parse + score + write output CSV)
  * end-to-end throughput (declarations / (pass1 + pass2) time)
  * peak RSS of the scorer process

Timings are the ones printed by risk_scorer itself (CLOCK_MONOTONIC, file
I/O included). The scorer is single-threaded. Standard library only.

Usage:
    python3 bench/run_bench.py --binary build/risk_scorer \
        --rows 100000 1000000 --runs 5
"""

import argparse
import os
import re
import statistics
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

RE_P1 = re.compile(r"Pass 1 complete: (\d+) declarations in ([\d.]+) sec")
RE_P2 = re.compile(r"Pass 2 complete: (\d+) declarations scored in ([\d.]+) sec")


def run_once(binary, inp, out):
    proc = subprocess.Popen([binary, "-i", inp, "-o", out],
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            text=True)
    stdout, stderr = proc.communicate()
    if proc.returncode != 0:
        sys.exit(f"risk_scorer failed ({proc.returncode}):\n{stdout}\n{stderr}")
    m1, m2 = RE_P1.search(stdout), RE_P2.search(stdout)
    if not (m1 and m2):
        sys.exit(f"could not parse risk_scorer output:\n{stdout}")
    n = int(m2.group(1))
    return n, float(m1.group(2)), float(m2.group(2))


def peak_rss_mb(binary, inp, out):
    """Run once more under os.wait4 to read the child's peak RSS."""
    pid = os.fork()
    if pid == 0:
        devnull = os.open(os.devnull, os.O_WRONLY)
        os.dup2(devnull, 1)
        os.dup2(devnull, 2)
        os.execv(binary, [binary, "-i", inp, "-o", out])
    _, status, rusage = os.wait4(pid, 0)
    if status != 0:
        sys.exit("risk_scorer failed during RSS measurement")
    return rusage.ru_maxrss / 1024.0  # Linux reports KiB


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--binary", default="build/risk_scorer")
    ap.add_argument("--rows", type=int, nargs="+", default=[100000, 1000000])
    ap.add_argument("--runs", type=int, default=5)
    ap.add_argument("--seed", type=int, default=12345)
    ap.add_argument("--workdir", default=os.path.join(HERE))
    args = ap.parse_args()

    print(f"runs per size: {args.runs} (median reported), seed: {args.seed}")
    print("| Rows | Pass 1 (decl/s) | Pass 2 (decl/s) | End-to-end time (s) "
          "| End-to-end (decl/s) | Peak RSS (MB) |")
    print("|---:|---:|---:|---:|---:|---:|")

    for rows in args.rows:
        inp = os.path.join(args.workdir, f"bench_{rows}.csv")
        out = os.path.join(args.workdir, f"bench_{rows}_scored.csv")
        subprocess.run([sys.executable, os.path.join(HERE, "generate_data.py"),
                        "--rows", str(rows), "--output", inp,
                        "--seed", str(args.seed)],
                       check=True, stdout=subprocess.DEVNULL)

        p1, p2, tot = [], [], []
        n = 0
        for _ in range(args.runs):
            n, t1, t2 = run_once(args.binary, inp, out)
            if t1 <= 0.0 or t2 <= 0.0:
                sys.exit(f"{rows} rows ran below the 1 ms timer resolution; "
                         "use a larger --rows value")
            p1.append(n / t1)
            p2.append(n / t2)
            tot.append(t1 + t2)
        rss = peak_rss_mb(args.binary, inp, out)
        t_med = statistics.median(tot)
        print(f"| {n:,} | {statistics.median(p1):,.0f} | {statistics.median(p2):,.0f} "
              f"| {t_med:.3f} | {n / t_med:,.0f} | {rss:.1f} |")
        sys.stdout.flush()
        os.remove(inp)
        os.remove(out)


if __name__ == "__main__":
    main()
