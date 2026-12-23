#!/usr/bin/env python3
"""Run every hardcoded map through lem_in and check the output.

Usage (from the repository root, after building, see below):
  python3 tools/run_all.py [--out DIR] [--builds opt,asan] [--ants 1,10,100,1000]
                           [--only REGEX] [--timeout SEC]
                           [--maps a.c,b.c] [--bindir DIR]

For each build x map x ant count: runs `build/lem_in_<build> MAP ANTS`,
measures wall time and peak RSS (GNU time %M, the "Maximum resident set
size" of `/usr/bin/time -v`), and checks the output with
tools/check.py. Writes DIR/results.csv and DIR/summary.md, and prints the
summary. Exit status 1 if any check failed.

Build the two binaries first:
  make -C libft
  make NAME=build/lem_in_opt OBJ_D=build/obj-opt CFLAGS="-Wall -Wextra -O2 -g"
  make NAME=build/lem_in_asan OBJ_D=build/obj-asan CFLAGS="-Wall -Wextra \
      -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined"
"""
import argparse
import csv
import os
import re
import resource
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check  # noqa: E402

OUT_LIMIT = 256 << 20  # max bytes of stdout per run (guards runaway loops)


def run(binary, name, ants, timeout, tmpdir):
    """Run one case. Returns (stdout, stderr, status, seconds, peak_kb).

    Peak RSS comes from GNU time (%M). Measuring with wait4() from here would
    be wrong: the child's ru_maxrss starts at the size of the forked python
    process.
    """
    out_path = os.path.join(tmpdir, "out.txt")
    err_path = os.path.join(tmpdir, "err.txt")
    rss_path = os.path.join(tmpdir, "rss.txt")
    env = dict(os.environ, LEMIN_DEBUG="0",
               ASAN_OPTIONS="detect_leaks=1:abort_on_error=0",
               UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1")
    cmd = ["/usr/bin/time", "-q", "-f", "%M", "-o", rss_path,
           "timeout", "-s", "KILL", str(timeout),
           binary, name, str(ants)]

    def limits():
        resource.setrlimit(resource.RLIMIT_FSIZE, (OUT_LIMIT, OUT_LIMIT))

    with open(out_path, "wb") as out, open(err_path, "wb") as err:
        t0 = time.perf_counter()
        status = subprocess.call(cmd, stdout=out, stderr=err, env=env,
                                 preexec_fn=limits)
        dt = time.perf_counter() - t0
    with open(out_path, errors="replace") as f:
        stdout = f.read()
    with open(err_path, errors="replace") as f:
        stderr = f.read()
    with open(rss_path) as f:
        kb = int(f.read().split()[-1])
    if status == 137:
        status = "timeout (or SIGKILL)"
    elif status > 128:
        status = f"signal {status - 128}"
    return stdout, stderr, status, dt, kb


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=None, help="result directory "
                    "(default: build/results)")
    ap.add_argument("--builds", default="opt,asan")
    ap.add_argument("--ants", default="1,10,100,1000")
    ap.add_argument("--only", default=".", help="regex on map names")
    ap.add_argument("--timeout", type=float, default=120)
    ap.add_argument("--maps", default="src/main.c,src/maps_big.c",
                    help="C files holding the map definitions")
    ap.add_argument("--bindir", default="build",
                    help="directory of the lem_in_<build> binaries")
    args = ap.parse_args()

    out_dir = args.out or "build/results"
    os.makedirs(out_dir, exist_ok=True)
    builds = args.builds.split(",")
    ant_counts = [int(a) for a in args.ants.split(",")]
    maps = check.parse_maps(*args.maps.split(","))
    names = [n for n in maps if re.search(args.only, n)]

    rows = []
    summary = []
    failed = False
    with tempfile.TemporaryDirectory() as tmpdir:
        for name in names:
            m = maps[name]
            map_errs = check.validate_map(m)
            adj = check.adjacency(m)
            expected = check.max_disjoint(m)
            s = {"name": name, "V": m["V"], "E": m["E"], "max": expected,
                 "paths": set(), "map": map_errs, "path": [], "move": [],
                 "run": []}
            for build in builds:
                binary = os.path.join(args.bindir, f"lem_in_{build}")
                s[build] = {"t": 0.0, "kb": 0}
                for ants in ant_counts:
                    stdout, stderr, status, dt, kb = run(
                        binary, name, ants, args.timeout, tmpdir)
                    res = check.check_run(m, stdout, ants, expected, adj)
                    run_errs = []
                    if status != 0:
                        run_errs.append(f"exit status: {status}")
                    if stderr.strip():
                        run_errs.append("stderr: " + stderr.strip()[:300])
                    tag = f"[{build}, {ants} ants] "
                    s["paths"].add(res["paths"])
                    s["path"] += [tag + e for e in res["path_errs"]]
                    s["move"] += [tag + e for e in res["move_errs"]]
                    s["run"] += [tag + e for e in run_errs]
                    s[build]["t"] = max(s[build]["t"], dt)
                    s[build]["kb"] = max(s[build]["kb"], kb)
                    ok = not (map_errs or res["path_errs"]
                              or res["move_errs"] or run_errs)
                    rows.append([name, m["V"], m["E"], build, ants,
                                 res["paths"], expected, res["turns"],
                                 "ok" if not res["path_errs"] else "FAIL",
                                 "ok" if not res["move_errs"] else "FAIL",
                                 status, f"{dt:.4f}", kb, len(stdout)])
                    failed |= not ok
            summary.append(s)
            bad = s["map"] or s["path"] or s["move"] or s["run"]
            print(f"{'FAIL' if bad else 'ok  '} {name}", file=sys.stderr)

    with open(os.path.join(out_dir, "results.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["map", "V", "E", "build", "ants", "paths", "max_paths",
                    "turns", "path_check", "move_check", "status",
                    "seconds", "peak_rss_kb", "stdout_bytes"])
        w.writerows(rows)

    lines = []
    head = ["map", "rooms", "tunnels", "paths/max", "paths", "moves", "run"]
    for b in builds:
        head += [f"{b} s", f"{b} MB"]
    lines.append("| " + " | ".join(head) + " |")
    lines.append("|" + "---|" * len(head))
    for s in summary:
        found = "/".join(str(p) for p in sorted(s["paths"]))
        cells = [s["name"], s["V"], s["E"], f"{found}/{s['max']}",
                 "FAIL" if s["path"] or s["map"] else "ok",
                 "FAIL" if s["move"] else "ok",
                 "FAIL" if s["run"] else "ok"]
        for b in builds:
            cells += [f"{s[b]['t']:.3f}", f"{s[b]['kb'] / 1024:.1f}"]
        lines.append("| " + " | ".join(str(c) for c in cells) + " |")
    lines.append("")
    lines.append("Time and memory: worst case over the ant counts "
                 f"{ant_counts}, output redirected to a file.")
    for s in summary:
        errs = s["map"] + s["path"] + s["move"] + s["run"]
        if errs:
            lines.append(f"\n{s['name']}:")
            lines += ["  " + e for e in errs[:12]]
            if len(errs) > 12:
                lines.append(f"  ... {len(errs) - 12} more")
    text = "\n".join(lines) + "\n"
    with open(os.path.join(out_dir, "summary.md"), "w") as f:
        f.write(text)
    print(text)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
