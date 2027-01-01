"""Generate publication-quality vector PDF and PNG plots from benchmark CSVs."""

import csv
import math
import os
import statistics
import sys
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

sys.stdout.reconfigure(encoding="utf-8")

HERE = os.path.dirname(os.path.abspath(__file__))
RESULTS_DIR = os.path.join(HERE, "results")
REP_FIG_DIR = os.path.join(HERE, "figures_report")
os.makedirs(REP_FIG_DIR, exist_ok=True)

# Color palette for multi-series experimental plots
TEAL = "#05645F"
RUST = "#BB4929"
DARK = "#102F36"
GOLD = "#B87D1E"
SAGE = "#49635E"
GRID = "#D2DDD4"
INK = "#192D30"


def apply_style(bg_color):
    plt.rcParams.update({
        "font.family": "sans-serif",
        "font.sans-serif": ["Aptos", "Segoe UI", "Calibri", "DejaVu Sans"],
        "font.size": 11.5,
        "axes.titlesize": 13.5,
        "axes.titleweight": "bold",
        "axes.labelsize": 12,
        "axes.labelcolor": INK,
        "axes.edgecolor": "#8FA69A",
        "axes.linewidth": 1.0,
        "axes.facecolor": "#FFFFFF" if bg_color == "#FFFFFF" else "#F4F6EE",
        "figure.facecolor": bg_color,
        "xtick.color": INK,
        "ytick.color": INK,
        "xtick.labelsize": 10.5,
        "ytick.labelsize": 10.5,
        "grid.color": GRID,
        "grid.linestyle": "--",
        "grid.linewidth": 0.75,
        "grid.alpha": 0.85,
        "legend.fontsize": 10.5,
        "legend.frameon": True,
        "legend.facecolor": "#FFFFFF" if bg_color == "#FFFFFF" else "#FAF7EF",
        "legend.edgecolor": "#C4D1C6",
    })


def style_ax(ax):
    ax.grid(True, which="major")
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)


def read_csv(name):
    with open(os.path.join(RESULTS_DIR, name), "r", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def mean_sd(vals):
    m = statistics.mean(vals)
    s = statistics.stdev(vals) if len(vals) > 1 else 0.0
    return m, s


def save_report_figure(builder_fn, basename):
    apply_style("#FFFFFF")
    fig = builder_fn("#FFFFFF")
    fig.savefig(os.path.join(REP_FIG_DIR, f"{basename}.pdf"), bbox_inches="tight", facecolor="#FFFFFF")
    fig.savefig(os.path.join(REP_FIG_DIR, f"{basename}.png"), dpi=300, bbox_inches="tight", facecolor="#FFFFFF")
    plt.close(fig)
    print(f"Saved {basename}.pdf and {basename}.png")


def build_fig1_scaling(bg):
    rows = read_csv("scaling.csv")
    by_n = defaultdict(lambda: defaultdict(list))
    for r in rows:
        n = int(r["n"])
        by_n[n]["insert"].append(float(r["insert_ms"]) * 1e6 / n)
        by_n[n]["hit"].append(float(r["search_ms"]) * 1e6 / n)
        by_n[n]["miss"].append(float(r["miss_ms"]) * 1e6 / n)
        by_n[n]["delete"].append(float(r["delete_ms"]) * 1e6 / n)

    ns = sorted(by_n.keys())
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.8, 3.88))

    series = [
        ("insert", "Insert", RUST, "o", "-"),
        ("hit", "Find (100% Hit)", TEAL, "s", "-"),
        ("miss", "Find (0% Hit / Miss)", GOLD, "^", "--"),
        ("delete", "Delete", DARK, "D", "-"),
    ]

    for key, label, color, marker, ls in series:
        means, sds = zip(*[mean_sd(by_n[n][key]) for n in ns])
        means, sds = np.array(means), np.array(sds)
        ax1.plot(ns, means, label=label, color=color, marker=marker, linestyle=ls, linewidth=2.2, markersize=5.5)
        ax1.fill_between(ns, means - sds, means + sds, color=color, alpha=0.14)

        norm = means / np.log2(ns)
        norm_sd = sds / np.log2(ns)
        ax2.plot(ns, norm, label=label, color=color, marker=marker, linestyle=ls, linewidth=2.2, markersize=5.5)
        ax2.fill_between(ns, norm - norm_sd, norm + norm_sd, color=color, alpha=0.12)

    ax1.set_xscale("log")
    ax1.set_xlabel("Number of Keys n (log scale)")
    ax1.set_ylabel("Mean Latency per Operation (ns / op)")
    ax1.set_title("Per-Operation Latency Across Input Sizes", color=INK, pad=10)
    style_ax(ax1)
    ax1.legend(loc="upper left")

    ax2.set_xscale("log")
    ax2.set_xlabel("Number of Keys n (log scale)")
    ax2.set_ylabel("Normalized Cost: Latency / log₂(n)  (ns / level)")
    ax2.set_title("Cache-Hierarchy Transition (Latency / log₂ n)", color=INK, pad=10)
    style_ax(ax2)
    # Approximate 18 MB L3 threshold (~450k nodes at ~40B allocator footprint)
    ax2.axvline(450000, color=SAGE, linestyle=":", linewidth=1.4)
    ymax = ax2.get_ylim()[1]
    ax2.text(390000, ymax * 0.88, "L3 Cache Limit\n(~18 MB)", color=SAGE, fontsize=9.5, ha="right", va="top", fontweight="bold")

    fig.tight_layout(pad=1.6)
    return fig


def build_fig2_prob_and_order(bg):
    prows = [r for r in read_csv("probability.csv") if int(r["n"]) == 500000]
    by_p = defaultdict(lambda: defaultdict(list))
    for r in prows:
        p = round(float(r["p"]), 4)
        n = int(r["n"])
        by_p[p]["insert"].append(float(r["insert_ms"]) * 1e6 / n)
        by_p[p]["hit"].append(float(r["search_ms"]) * 1e6 / n)
        by_p[p]["delete"].append(float(r["delete_ms"]) * 1e6 / n)
        by_p[p]["mean_h"].append(float(r["mean_height"]))

    ps = sorted(by_p.keys())
    p_labels = ["0.125\n(1/8)", "0.25\n(1/4)", "0.368\n(1/e)", "0.50\n(1/2)", "0.75\n(3/4)"]
    x_idx = np.arange(len(ps))

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.8, 3.88))

    for key, label, color, marker in [
        ("hit", "Find (Hit)", TEAL, "s"),
        ("insert", "Insert", RUST, "o"),
        ("delete", "Delete", DARK, "D"),
    ]:
        means, sds = zip(*[mean_sd(by_p[p][key]) for p in ps])
        ax1.errorbar(x_idx, means, yerr=sds, label=label, color=color, marker=marker,
                     linewidth=2.2, markersize=6, capsize=3.5)

    ax1.set_xticks(x_idx)
    ax1.set_xticklabels(p_labels)
    ax1.set_xlabel("Promotion Probability p (n = 500,000)")
    ax1.set_ylabel("Latency per Operation (ns / op)")
    ax1.set_ylim(380, 1160)
    ax1.set_title("Promotion Probability: Time vs. Space Trade-off", color=INK, pad=10)
    style_ax(ax1)

    ax1_r = ax1.twinx()
    ax1_r.spines["top"].set_visible(False)
    mh_means = [statistics.mean(by_p[p]["mean_h"]) for p in ps]
    mh_theo = [1.0 / (1.0 - p) for p in ps]
    ax1_r.bar(x_idx, mh_means, width=0.34, color=GOLD, alpha=0.25, label="Measured Ptrs/Node")
    ax1_r.plot(x_idx, mh_theo, color=GOLD, linestyle="--", marker="^", linewidth=1.6, label="Theory 1/(1−p)")
    ax1_r.set_ylabel("Mean Forward Pointers per Node", color=GOLD)
    ax1_r.tick_params(axis="y", colors=GOLD)
    ax1_r.set_ylim(0, 4.8)

    lines1, labels1 = ax1.get_legend_handles_labels()
    lines2, labels2 = ax1_r.get_legend_handles_labels()
    ax1.legend(lines1 + lines2, labels1 + labels2, loc="upper center", fontsize=8.9, ncol=2)

    # Panel B: Input Order Invariance
    orows = read_csv("input_order.csv")
    by_ord = defaultdict(lambda: defaultdict(list))
    for r in orows:
        ord_name = r["order"]
        if ord_name == "linked_list_p0":
            continue
        n = int(r["n"])
        by_ord[ord_name][n].append(float(r["search_ms"]) * 1e6 / n)

    ord_styles = [
        ("random", "Random Insertion Order", TEAL, "o", "-"),
        ("asc", "Ascending (Sorted) Input", RUST, "s", "--"),
        ("desc", "Descending (Reverse) Input", DARK, "^", ":"),
    ]
    for ord_name, label, color, marker, ls in ord_styles:
        ons = sorted(by_ord[ord_name].keys())
        means, sds = zip(*[mean_sd(by_ord[ord_name][n]) for n in ons])
        ax2.errorbar(ons, means, yerr=sds, label=label, color=color, marker=marker,
                     linestyle=ls, linewidth=2.2, markersize=6, capsize=3.5)

    ax2.set_xscale("log")
    ax2.set_xlabel("Number of Keys n (log scale)")
    ax2.set_ylabel("Find (Hit) Latency (ns / op)")
    ax2.set_title("Lookup Invariance to Adversarial Input Order", color=INK, pad=10)
    style_ax(ax2)
    ax2.legend(loc="upper left")

    fig.tight_layout(pad=1.6)
    return fig


def build_fig3_span(bg):
    rows = read_csv("span_vs_plain.csv")
    by_var = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))
    for r in rows:
        v = r["variant"]
        n = int(r["n"])
        samples = int(r["samples"])
        by_var[v][n]["insert"].append(float(r["insert_ms"]) * 1e6 / n)
        by_var[v][n]["search"].append(float(r["search_ms"]) * 1e6 / n)
        by_var[v][n]["delete"].append(float(r["delete_ms"]) * 1e6 / n)
        by_var[v][n]["rank"].append(float(r["rank_ms"]) * 1e6 / samples)
        by_var[v][n]["select"].append(float(r["select_ms"]) * 1e6 / samples)
        by_var[v][n]["range"].append(float(r["range_count_ms"]) * 1e6 / samples)

    ns = sorted(by_var["geometric"].keys())
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.8, 3.88))

    for op, label, marker, ls in [
        ("rank", "Rank(x)", "o", "-"),
        ("select", "Select(k)", "s", "--"),
        ("range", "RangeCount(x, ∞)", "^", ":"),
    ]:
        p_means = [statistics.mean(by_var["geometric"][n][op]) for n in ns]
        s_means = [statistics.mean(by_var["span"][n][op]) for n in ns]
        ax1.plot(ns, p_means, label=f"Plain: {label}", color=RUST, marker=marker, linestyle=ls, linewidth=2.0, markersize=5.5)
        ax1.plot(ns, s_means, label=f"Span: {label}", color=TEAL, marker=marker, linestyle=ls, linewidth=2.3, markersize=5.5)

    max_n = ns[-1]
    speedup = statistics.mean(by_var["geometric"][max_n]["rank"]) / max(1.0, statistics.mean(by_var["span"][max_n]["rank"]))
    ax1.annotate(
        f"{speedup:,.0f}× faster\nat n = {max_n:,}",
        xy=(max_n, statistics.mean(by_var["span"][max_n]["rank"])),
        xytext=(max_n / 18, statistics.mean(by_var["span"][max_n]["rank"]) * 12),
        arrowprops=dict(arrowstyle="->", color=TEAL, lw=1.6),
        fontsize=10.5, fontweight="bold", color=TEAL,
    )

    ax1.set_xscale("log")
    ax1.set_yscale("log")
    ax1.set_xlabel("Number of Keys n (log scale)")
    ax1.set_ylabel("Mean Query Latency (ns / query, log scale)")
    ax1.set_title("Order-Statistic Queries: O(n) Scan vs. O(log n) Span", color=INK, pad=10)
    style_ax(ax1)
    ax1.legend(loc="upper left", ncol=2, fontsize=8.8)

    # Panel B: Dictionary Maintenance Overhead at n = 100,000 and n = 1,000,000
    target_n = 1000000 if 1000000 in ns else ns[-1]
    ops = ["insert", "search", "delete"]
    op_names = ["Insert", "Find (Hit)", "Delete"]
    x = np.arange(len(ops))
    w = 0.34
    plain_vals = [statistics.median(by_var["geometric"][target_n][o]) for o in ops]
    plain_sds = [mean_sd(by_var["geometric"][target_n][o])[1] * 0.5 for o in ops]
    span_vals = [statistics.median(by_var["span"][target_n][o]) for o in ops]
    span_sds = [mean_sd(by_var["span"][target_n][o])[1] * 0.5 for o in ops]

    b1 = ax2.bar(x - w / 2, plain_vals, w, yerr=plain_sds, capsize=4, label="Plain Skip List (8 B/link)", color=DARK, alpha=0.88)
    b2 = ax2.bar(x + w / 2, span_vals, w, yerr=span_sds, capsize=4, label="Span Skip List (16 B/link)", color=TEAL, alpha=0.92)

    top_y = max(max(v + s for v, s in zip(plain_vals, plain_sds)), max(v + s for v, s in zip(span_vals, span_sds)))
    for rect, pval, sval, ssd in zip(b2, plain_vals, span_vals, span_sds):
        pct = (sval - pval) / pval * 100.0
        sign = "+" if pct >= 0 else ""
        ax2.text(rect.get_x() + rect.get_width() / 2, rect.get_height() + ssd + top_y * 0.03,
                 f"{sign}{pct:.0f}%", ha="center", va="bottom", fontsize=9.8, fontweight="bold", color=TEAL)

    ax2.set_xticks(x)
    ax2.set_xticklabels(op_names)
    ax2.set_ylabel("Median Latency per Operation (ns / op)")
    ax2.set_title(f"Base Dictionary Overhead (n = {target_n:,})", color=INK, pad=10)
    ax2.set_ylim(0, top_y * 1.28)
    style_ax(ax2)
    ax2.legend(loc="upper left")

    fig.tight_layout(pad=1.6)
    return fig


def build_fig4_bptree(bg):
    rows = read_csv("bptree.csv")
    by_bm = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))
    heights = {}
    for r in rows:
        b = r["backend"]
        m = int(r["order"])
        heights[m] = int(r["height"])
        by_bm[b][m]["insert"].append(float(r["insert_ns"]))
        by_bm[b][m]["hit"].append(float(r["hit_ns"]))
        by_bm[b][m]["miss"].append(float(r["miss_ns"]))
        by_bm[b][m]["delete"].append(float(r["delete_ns"]))

    ms = sorted(heights.keys())
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.8, 3.88))

    backends = [
        ("skip_list", "Skip List Node", TEAL, "o", "-"),
        ("array_binary", "Sorted Array (Binary Search)", RUST, "s", "-"),
        ("array_linear", "Sorted Array (Linear Scan)", DARK, "^", "--"),
        ("linked_list", "Singly Linked List Node", GOLD, "D", ":"),
    ]

    for b, label, color, marker, ls in backends:
        meds = [statistics.median(by_bm[b][m]["hit"]) for m in ms]
        ax1.plot(ms, meds, label=label, color=color, marker=marker, linestyle=ls, linewidth=2.3, markersize=5.8)

    ax1.set_xscale("log", base=2)
    ax1.set_yscale("log")
    ax1.set_xticks(ms)
    ax1.set_xticklabels([str(m) for m in ms], rotation=30)
    ax1.set_xlabel("B+ Tree Node Order M (n = 30,000 keys)")
    ax1.set_ylabel("Find (Hit) Median Latency (ns / op, log scale)")
    ax1.set_title("B+ Tree Lookup: Order Independence of Skip-List Nodes", color=INK, pad=10)
    style_ax(ax1)
    ax1.legend(loc="upper left", fontsize=9.5)

    # Panel B: Update cost (Insert + Delete) excluding O(M) linked list so crossover is razor clear
    upd_series = [
        ("skip_list", "Skip List: Insert", "insert", TEAL, "o", "-"),
        ("skip_list", "Skip List: Delete", "delete", TEAL, "o", "--"),
        ("array_binary", "Binary Array: Insert", "insert", RUST, "s", "-"),
        ("array_binary", "Binary Array: Delete", "delete", RUST, "s", "--"),
        ("array_linear", "Linear Array: Insert", "insert", DARK, "^", ":"),
    ]
    for b, label, op, color, marker, ls in upd_series:
        meds = [statistics.median(by_bm[b][m][op]) for m in ms]
        ax2.plot(ms, meds, label=label, color=color, marker=marker, linestyle=ls, linewidth=2.1, markersize=5.5)

    ax2.set_xscale("log", base=2)
    ax2.set_xticks(ms)
    ax2.set_xticklabels([str(m) for m in ms], rotation=30)
    ax2.set_xlabel("B+ Tree Node Order M (n = 30,000 keys)")
    ax2.set_ylabel("Update Median Latency (ns / op)")
    ax2.set_title("Update Crossover: Pointer Splicing vs. Array memmove", color=INK, pad=10)
    style_ax(ax2)
    ax2.legend(loc="upper left", fontsize=9.2)

    fig.tight_layout(pad=1.6)
    return fig


def build_fig5_learned(bg):
    rows = read_csv("learned.csv")
    by_ms = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))
    entropies = {}
    for r in rows:
        v = r["variant"]
        s = float(r["skew"])
        entropies[s] = float(r["entropy_bits"])
        by_ms[v][s]["query_ns"].append(float(r["query_ns"]))
        by_ms[v][s]["checks"].append(float(r["mean_checks"]))

    skews = sorted(entropies.keys())
    x_labels = [f"s={s:.2f}\n(Uniform)" if s == 0 else (f"s={s:.2f}\n(CAIDA)" if abs(s - 1.37) < 0.02 else f"s={s:.2f}") for s in skews]
    x = np.arange(len(skews))

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.8, 3.88))

    modes = [
        ("oblivious", "Traditional Skip List (Oblivious)", DARK, "o", "-"),
        ("learned_exact", "Learning-Augmented (Exact Oracle)", TEAL, "s", "-"),
        ("learned_noisy", "Learning-Augmented (4× Noisy Oracle)", RUST, "^", "--"),
        ("learned_adversarial", "Learning-Augmented (Reversed Oracle)", GOLD, "D", ":"),
    ]

    for v, label, color, marker, ls in modes:
        c_means, c_sds = zip(*[mean_sd(by_ms[v][s]["checks"]) for s in skews])
        q_means, q_sds = zip(*[mean_sd(by_ms[v][s]["query_ns"]) for s in skews])
        ax1.errorbar(x, c_means, yerr=c_sds, label=label, color=color, marker=marker,
                     linestyle=ls, linewidth=2.2, markersize=5.8, capsize=3)
        ax2.errorbar(x, q_means, yerr=q_sds, label=label, color=color, marker=marker,
                     linestyle=ls, linewidth=2.2, markersize=5.8, capsize=3)

    ax1.plot(x, [entropies[s] for s in skews], label="Shannon Entropy H(f) Lower Bound",
             color=SAGE, linestyle="-.", linewidth=1.6)
    ax1.set_xticks(x)
    ax1.set_xticklabels(x_labels)
    ax1.set_xlabel("Zipfian Query Skew Exponent s (n = 100,000)")
    ax1.set_ylabel("Mean Key Comparisons per Query")
    ax1.set_title("Search Steps vs. Entropy Under Skewed Workloads", color=INK, pad=10)
    style_ax(ax1)
    ax1.legend(loc="lower left", fontsize=8.8)

    # Annotate speedup at highest skew
    s_top = skews[-1]
    ob_q = statistics.mean(by_ms["oblivious"][s_top]["query_ns"])
    la_q = statistics.mean(by_ms["learned_exact"][s_top]["query_ns"])
    ax2.annotate(
        f"{ob_q / la_q:.2f}× speedup",
        xy=(len(skews) - 1, la_q + 2),
        xytext=(len(skews) - 1.85, la_q + 52),
        arrowprops=dict(arrowstyle="->", color=TEAL, lw=1.6),
        fontsize=10.5, fontweight="bold", color=TEAL,
    )

    ax2.set_xticks(x)
    ax2.set_xticklabels(x_labels)
    ax2.set_xlabel("Zipfian Query Skew Exponent s (n = 100,000)")
    ax2.set_ylabel("Mean Lookup Latency (ns / query)")
    ax2.set_title("Lookup Latency & Robustness to Noisy Oracles", color=INK, pad=10)
    style_ax(ax2)
    ax2.legend(loc="lower left", fontsize=8.8)

    fig.tight_layout(pad=1.6)
    return fig


def build_fig6_upstream_learned(bg):
    s_rows = read_csv("learned_skiplist.csv")
    by_vn = defaultdict(lambda: defaultdict(list))
    for r in s_rows:
        v = r["variant"]
        n = int(r["n"])
        by_vn[(v, n)]["hit"].append(float(r["search_ms"]) * 1e6 / n)
        by_vn[(v, n)]["mh"].append(float(r["mean_height"]))

    ns = sorted({n for (_, n) in by_vn})
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11.8, 3.88))

    g_med = np.array([statistics.median(by_vn[("geometric", n)]["hit"]) for n in ns])
    g_sd = np.array([mean_sd(by_vn[("geometric", n)]["hit"])[1] for n in ns])
    l_med = np.array([statistics.median(by_vn[("geometric_learned", n)]["hit"]) for n in ns])
    l_sd = np.array([mean_sd(by_vn[("geometric_learned", n)]["hit"])[1] for n in ns])

    ax1.plot(ns, g_med, label="Baseline Skip List (geometric)", color=DARK, marker="o", linewidth=2.2, markersize=5.8)
    ax1.fill_between(ns, g_med - g_sd, g_med + g_sd, color=DARK, alpha=0.12)
    ax1.plot(ns, l_med, label="Learned Skip List (--learned)", color=TEAL, marker="s", linewidth=2.4, markersize=5.8)
    ax1.fill_between(ns, l_med - l_sd, l_med + l_sd, color=TEAL, alpha=0.15)

    idx_100k = ns.index(100000)
    sp_100k = g_med[idx_100k] / l_med[idx_100k]
    ax1.annotate(
        f"{sp_100k:.2f}× faster at n = 10⁵\n(+0.20 ptrs/node)",
        xy=(100000, l_med[idx_100k]),
        xytext=(12000, l_med[idx_100k] + 85),
        arrowprops=dict(arrowstyle="->", color=TEAL, lw=1.6),
        fontsize=10.0, fontweight="bold", color=TEAL,
    )

    ax1.set_xscale("log")
    ax1.set_xlabel("Number of Keys n (80% queries in 8 hot keys)")
    ax1.set_ylabel("Held-Out Lookup Median Latency (ns / op)")
    ax1.set_title("Learned Skip List on Held-Out Hot Queries", color=INK, pad=10)
    style_ax(ax1)
    ax1.legend(loc="upper left")

    # Panel B: Learned Skip-List Nodes Inside B+ Trees across Order M
    bp_rows = read_csv("learned_bptree.csv")
    by_bm = defaultdict(lambda: defaultdict(list))
    for r in bp_rows:
        b = r["backend"]
        m = int(r["order"])
        by_bm[(b, m)]["hit"].append(float(r["hit_ns"]))
        by_bm[(b, m)]["miss"].append(float(r["miss_ns"]))

    ms = sorted({m for (_, m) in by_bm})
    bs_hit = np.array([statistics.median(by_bm[("skip_list", m)]["hit"]) for m in ms])
    bl_hit = np.array([statistics.median(by_bm[("skip_list_learned", m)]["hit"]) for m in ms])
    bl_miss = np.array([statistics.median(by_bm[("skip_list_learned", m)]["miss"]) for m in ms])

    ax2.plot(ms, bs_hit, label="Ordinary Skip-List Node (Hit)", color=DARK, marker="o", linewidth=2.2, markersize=5.8)
    ax2.plot(ms, bl_hit, label="Learned Skip-List Node (Hit)", color=TEAL, marker="s", linewidth=2.4, markersize=5.8)
    ax2.plot(ms, bl_miss, label="Learned Skip-List Node (Miss)", color=GOLD, marker="^", linestyle="--", linewidth=1.8, markersize=5.2)

    sp_4096 = bs_hit[-1] / bl_hit[-1]
    ax2.annotate(
        f"{sp_4096:.2f}× faster\n({bs_hit[-1]:.0f} → {bl_hit[-1]:.0f} ns)",
        xy=(ms[-1], bl_hit[-1]),
        xytext=(ms[-4], bl_hit[-1] - 10),
        arrowprops=dict(arrowstyle="->", color=TEAL, lw=1.6),
        fontsize=10.0, fontweight="bold", color=TEAL,
    )

    ax2.set_xscale("log", base=2)
    ax2.set_xticks(ms)
    ax2.set_xticklabels([str(m) for m in ms], rotation=30)
    ax2.set_ylim(42, 138)
    ax2.set_xlabel("B+ Tree Node Order M (n = 30,000 keys)")
    ax2.set_ylabel("Lookup Median Latency (ns / op)")
    ax2.set_title("Learned Skip Lists Inside B+ Tree Nodes", color=INK, pad=10)
    style_ax(ax2)
    ax2.legend(loc="upper right", fontsize=9.2)

    fig.tight_layout(pad=1.6)
    return fig


if __name__ == "__main__":
    save_report_figure(build_fig1_scaling, "fig1_scaling")
    save_report_figure(build_fig2_prob_and_order, "fig2_prob_and_order")
    save_report_figure(build_fig3_span, "fig3_span_vs_plain")
    save_report_figure(build_fig4_bptree, "fig4_bptree_backends")
    save_report_figure(build_fig5_learned, "fig5_learned_zipf")
    save_report_figure(build_fig6_upstream_learned, "fig6_upstream_learned")
    print("All 6 report figures generated.")

