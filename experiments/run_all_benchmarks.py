"""Run all skip list and B+ tree benchmark suites and write CSV outputs.

Prerequisites:
    Build the test and benchmark executables into ./build first:
        make build/test_skip_list build/test_span_skip_list build/test_bptree
        make build/benchmark build/benchmark_span build/benchmark_bptree build/benchmark_learned
"""

import os
import subprocess
import sys
import time

sys.stdout.reconfigure(encoding="utf-8")

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
BUILD_DIR = os.path.join(ROOT, "build")
OUT_DIR = os.path.join(HERE, "results")
os.makedirs(OUT_DIR, exist_ok=True)

EXE_EXT = ".exe" if os.name == "nt" else ""


def bin_path(name):
    return os.path.join(BUILD_DIR, name + EXE_EXT)


def run_cmd(args):
    proc = subprocess.run(args, capture_output=True, text=True, check=True)
    return proc.stdout.strip()


def parse_csv_lines(text):
    lines = [line.strip() for line in text.splitlines() if line.strip()]
    return lines[0], lines[1:]


def write_csv(filename, header, rows):
    path = os.path.join(OUT_DIR, filename)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(header + "\n" + "\n".join(rows) + "\n")


def run_tests():
    print("[1/7] Running unit tests...")
    for name in ["test_skip_list", "test_span_skip_list", "test_bptree"]:
        out = run_cmd([bin_path(name)])
        print(f"  {name}: {out}")


def run_scaling():
    print("[2/7] Running Suite 1: Skip list size scaling (n = 1e3 .. 3e6)...")
    exe = bin_path("benchmark")
    configs = [
        (1000, 10), (3000, 10), (10000, 10), (30000, 10),
        (100000, 10), (300000, 10), (1000000, 10), (3000000, 5),
    ]
    rows, header = [], None
    for n, reps in configs:
        for r in range(reps):
            out = run_cmd([exe, "-n", str(n), "-p", "0.5", "-s", str(42 + r), "--miss"])
            h, data = parse_csv_lines(out)
            header = header or h
            rows.extend(data)
    write_csv("scaling.csv", header, rows)


def run_probability():
    print("[3/7] Running Suite 2A: Promotion probability p trade-off...")
    exe = bin_path("benchmark")
    probs = ["0.125", "0.25", "0.36787944", "0.5", "0.75"]
    rows, header = [], None
    for n in [100000, 500000]:
        for p in probs:
            for r in range(10):
                out = run_cmd([exe, "-n", str(n), "-p", p, "-s", str(42 + r), "--miss"])
                h, data = parse_csv_lines(out)
                header = header or h
                rows.extend(data)
    write_csv("probability.csv", header, rows)


def run_input_order():
    print("[4/7] Running Suite 2B: Insertion order invariance and p = 0 baseline...")
    exe = bin_path("benchmark")
    rows, header = [], None
    for order in ["random", "asc", "desc"]:
        for n in [1000, 10000, 100000, 500000]:
            reps = 10 if n <= 100000 else 5
            for r in range(reps):
                out = run_cmd([exe, "-n", str(n), "-p", "0.5", "-s", str(42 + r), "--order", order, "--miss"])
                h, data = parse_csv_lines(out)
                header = header or ("order," + h)
                rows.extend(f"{order},{d}" for d in data)
    for n in [1000, 3000, 10000, 20000]:
        for r in range(3):
            out = run_cmd([exe, "-n", str(n), "-p", "0", "-s", str(42 + r), "--order", "random", "--miss"])
            _, data = parse_csv_lines(out)
            rows.extend(f"linked_list_p0,{d}" for d in data)
    write_csv("input_order.csv", header, rows)


def run_span_comparison():
    print("[5/7] Running Suite 3: Plain vs. Span skip list order statistics...")
    plain_exe, span_exe = bin_path("benchmark"), bin_path("benchmark_span")
    configs = [(1000, 10), (3000, 10), (10000, 10), (30000, 10), (100000, 10), (300000, 5), (1000000, 3)]
    rows, header = [], None
    for n, reps in configs:
        for exe in [plain_exe, span_exe]:
            for r in range(reps):
                out = run_cmd([exe, "-n", str(n), "-p", "0.5", "-s", str(42 + r), "--order-stats"])
                h, data = parse_csv_lines(out)
                header = header or h
                rows.extend(data)
    write_csv("span_vs_plain.csv", header, rows)


def run_bptree():
    print("[6/7] Running Suite 4: B+ tree intra-node backends across order M...")
    bp_exe = bin_path("benchmark_bptree")
    orders = [(16, 10), (32, 10), (64, 10), (128, 10), (256, 10), (512, 10), (1024, 8), (2048, 6), (4096, 5)]
    rows, header = [], None
    for m, reps in orders:
        out = run_cmd([bp_exe, "-n", "30000", "-m", str(m), "-r", str(reps), "-s", "42"])
        h, data = parse_csv_lines(out)
        header = header or h
        rows.extend(data)
    write_csv("bptree.csv", header, rows)


def run_learned():
    print("[7/7] Running Suite 5: Learning-augmented hotspot and Zipfian workloads...")
    plain_exe = bin_path("benchmark")
    span_exe = bin_path("benchmark_span")
    bp_exe = bin_path("benchmark_bptree")
    la_exe = bin_path("benchmark_learned")

    # 5A: Standalone learned skip list on 80/20 hotspot stream across input sizes
    configs = [(1000, 10), (3000, 10), (10000, 10), (30000, 10), (100000, 10), (300000, 8), (1000000, 5)]
    rows, header = [], None
    for n, reps in configs:
        for r in range(reps):
            out = run_cmd([plain_exe, "-n", str(n), "-p", "0.5", "-s", str(42 + r), "--learned"])
            h, data = parse_csv_lines(out)
            header = header or h
            rows.extend(data)
    write_csv("learned_skiplist.csv", header, rows)

    # 5B: Promotion probability and Span skip list under --learned
    rows, header = [], None
    for exe in [plain_exe, span_exe]:
        for r in range(8):
            out = run_cmd([exe, "-n", "100000", "-s", str(42 + r), "--learned", "--order-stats"])
            h, data = parse_csv_lines(out)
            header = header or h
            rows.extend(data)
    write_csv("learned_skiplist_p_span.csv", header, rows)

    # 5C: Learned skip-list nodes inside B+ trees across order M
    orders = [(16, 10), (32, 10), (64, 10), (128, 10), (256, 10), (512, 10), (1024, 10), (2048, 10), (4096, 10)]
    rows, header = [], None
    for m, reps in orders:
        out = run_cmd([bp_exe, "-n", "30000", "-m", str(m), "-r", str(reps), "-s", "42", "--learned"])
        h, data = parse_csv_lines(out)
        header = header or h
        rows.extend(data)
    write_csv("learned_bptree.csv", header, rows)

    # 5D: Parametric Zipfian skew and noisy/reversed frequency predictions
    out = run_cmd([la_exe, "-n", "100000", "-q", "300000", "-r", "8", "-s", "42"])
    with open(os.path.join(OUT_DIR, "learned.csv"), "w", encoding="utf-8", newline="\n") as f:
        f.write(out + "\n")


if __name__ == "__main__":
    t0 = time.time()
    run_tests()
    run_scaling()
    run_probability()
    run_input_order()
    run_span_comparison()
    run_bptree()
    run_learned()
    print(f"All benchmark suites finished in {time.time() - t0:.1f}s.")
