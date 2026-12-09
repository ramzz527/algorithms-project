#!/usr/bin/env python3
"""results/*_summary.csv -> figures/*.png  (점: 5회 실행의 중앙값, 오차 막대: 최솟값~최댓값)"""
import os

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RES, FIG = os.path.join(ROOT, "results"), os.path.join(ROOT, "figures")
os.makedirs(FIG, exist_ok=True)

# 고정 순서 범주색(구조마다 항상 같은 색) + 마커로 이중 부호화. 기준선은 회색 점선.
STYLE = {
    "Trie":        dict(color="#257de0", marker="o", ls="-"),
    "Radix":       dict(color="#f47230", marker="s", ls="-"),
    "TST":         dict(color="#00b894", marker="^", ls="-"),
    "SortedArray": dict(color="#8a8a8a", marker="D", ls="--"),
}
MAIN = ["Trie", "Radix", "TST"]
plt.rcParams.update({
    "figure.dpi": 150, "font.size": 10, "axes.spines.top": False, "axes.spines.right": False,
    "axes.grid": True, "grid.color": "#e6e6e6", "grid.linewidth": 0.8, "axes.axisbelow": True,
    "lines.linewidth": 2, "lines.markersize": 6, "legend.frameon": False,
})

q = pd.read_csv(os.path.join(RES, "queries_summary.csv"))
b = pd.read_csv(os.path.join(RES, "build_summary.csv"))


def line(ax, df, x, structures, label_end=True):
    for s in structures:
        d = df[df.structure == s].sort_values(x)
        err = [d.us_per_query - d.us_per_query_min, d.us_per_query_max - d.us_per_query]
        ax.errorbar(d[x], d.us_per_query, yerr=err, capsize=3, label=s, **STYLE[s])


def save(fig, name):
    fig.tight_layout()
    fig.savefig(os.path.join(FIG, name), bbox_inches="tight")
    plt.close(fig)


# 1. 실험 A: 사전 크기 N vs 질의당 검색 시간 (m=3, k=10)
A = q[q.dataset.str.match(r"real_\d+$") & (q.m == 3) & (q.k == 10)].copy()
A["N"] = A.dataset.str.split("_").str[1].astype(int)
fig, ax = plt.subplots(figsize=(6, 3.8))
line(ax, A, "N", MAIN + ["SortedArray"])
ax.set_xscale("log"); ax.set_xticks([1e3, 1e4, 5e4, 1e5]); ax.set_xticklabels(["1K", "10K", "50K", "100K"])
ax.set_xlabel("dictionary size N"); ax.set_ylabel("μs per query")
ax.set_title("Exp A. Query time vs N (m=3, k=10)", loc="left")
ax.legend(); save(fig, "fig1_A_query_time_vs_N.png")

# 2. 실험 A/D: N vs 메모리
B = b[b.dataset.str.match(r"real_\d+$")].copy()
B["N"] = B.dataset.str.split("_").str[1].astype(int)
fig, axs = plt.subplots(1, 2, figsize=(10, 3.8))
for s in MAIN + ["SortedArray"]:
    d = B[B.structure == s].sort_values("N")
    axs[0].plot(d.N, d.bytes / 2**20, label=s, **STYLE[s])
    axs[1].plot(d.N, d.bytes_per_word, label=s, **STYLE[s])
for ax in axs:
    ax.set_xscale("log"); ax.set_xticks([1e3, 1e4, 5e4, 1e5]); ax.set_xticklabels(["1K", "10K", "50K", "100K"])
    ax.set_xlabel("dictionary size N")
axs[0].set_ylabel("MiB"); axs[0].set_title("Total allocated memory", loc="left")
axs[1].set_ylabel("bytes per word"); axs[1].set_title("Memory per word", loc="left")
axs[1].set_ylim(bottom=0); axs[0].legend()
save(fig, "fig2_D_memory_vs_N.png")

# 3. 실험 B: 접두사 길이 m (N=100K, k=10)
Bq = q[(q.dataset == "real_100000") & (q.k == 10)]
fig, axs = plt.subplots(1, 2, figsize=(10, 3.8))
line(axs[0], Bq, "m", MAIN + ["SortedArray"])
axs[0].set_xlabel("prefix length m"); axs[0].set_ylabel("μs per query")
axs[0].set_title("Exp B. Query time vs m (N=100K, k=10)", loc="left"); axs[0].legend()
for s in MAIN:
    d = Bq[Bq.structure == s].sort_values("m")
    axs[1].plot(d.m, d.visited_per_query, label=s, **STYLE[s])
axs[1].set_xlabel("prefix length m"); axs[1].set_ylabel("nodes visited per query")
axs[1].set_title("Nodes visited (operation count)", loc="left")
for ax in axs: ax.set_xticks([1, 3, 5, 8]); ax.set_ylim(bottom=0)
save(fig, "fig3_B_query_time_vs_m.png")

# 4. 실험 B: 추천 수 k (N=100K, m=3)
Bk = q[(q.dataset == "real_100000") & (q.m == 3)]
fig, ax = plt.subplots(figsize=(6, 3.8))
line(ax, Bk, "k", MAIN + ["SortedArray"])
ax.set_xticks([5, 10, 20]); ax.set_xlabel("max results k"); ax.set_ylabel("μs per query"); ax.set_ylim(bottom=0)
ax.set_title("Exp B. Query time vs k (N=100K, m=3)", loc="left"); ax.legend()
save(fig, "fig4_B_query_time_vs_k.png")

# 5. 실험 C: 접두사 분포 (N=100K)
DS = ["shared_100000", "real_100000", "random_100000"]
DL = ["shared prefixes", "real words", "random strings"]
x = np.arange(len(DS)); w = 0.26
fig, axs = plt.subplots(1, 3, figsize=(13, 3.8))
for i, s in enumerate(MAIN):
    bb = b[b.structure == s].set_index("dataset").loc[DS]
    qq = q[(q.structure == s) & (q.m == 3) & (q.k == 10)].set_index("dataset").loc[DS]
    kw = dict(width=w - 0.02, color=STYLE[s]["color"], label=s)
    axs[0].bar(x + (i - 1) * w, qq.us_per_query, yerr=[qq.us_per_query - qq.us_per_query_min, qq.us_per_query_max - qq.us_per_query], capsize=2, **kw)
    axs[1].bar(x + (i - 1) * w, bb.nodes / 1e3, **kw)
    axs[2].bar(x + (i - 1) * w, bb.bytes / 2**20, **kw)
for ax, t, yl in zip(axs, ["Query time (m=3, k=10)", "Node count", "Total memory"], ["μs per query", "thousand nodes", "MiB"]):
    ax.set_xticks(x); ax.set_xticklabels(DL); ax.set_title(t, loc="left"); ax.set_ylabel(yl); ax.grid(axis="x", visible=False)
axs[0].legend()
fig.suptitle("Exp C. Effect of prefix distribution (N=100K)", x=0.01, ha="left")
save(fig, "fig5_C_distribution.png")

# 6. 실험 D: 구축 시간
DS6 = ["real_1000", "real_10000", "real_50000", "real_100000", "shared_100000", "random_100000"]
L6 = ["real 1K", "real 10K", "real 50K", "real 100K", "shared 100K", "random 100K"]
x = np.arange(len(DS6))
fig, ax = plt.subplots(figsize=(9, 3.8))
for i, s in enumerate(MAIN):
    bb = b[b.structure == s].set_index("dataset").loc[DS6]
    ax.bar(x + (i - 1) * w, bb.build_ms, width=w - 0.02, color=STYLE[s]["color"], label=s,
           yerr=[bb.build_ms - bb.build_ms_min, bb.build_ms_max - bb.build_ms], capsize=2)
ax.set_xticks(x); ax.set_xticklabels(L6); ax.set_ylabel("ms"); ax.grid(axis="x", visible=False)
ax.set_title("Exp D. Build time (insert N words into empty structure)", loc="left"); ax.legend()
save(fig, "fig6_D_build_time.png")

# 7. 이론 vs 실측: 방문 노드 수 대비 시간
fig, ax = plt.subplots(figsize=(6, 4.2))
Q7 = q[(q.structure.isin(MAIN)) & (q.dataset.str.endswith("100000"))]  # N=100K 사전(실제·합성)만
for s in MAIN:
    d = Q7[Q7.structure == s]
    ax.scatter(d.visited_per_query, d.us_per_query, s=36, color=STYLE[s]["color"], marker=STYLE[s]["marker"],
               edgecolor="white", linewidth=1, label=s)
    k_ = np.polyfit(d.visited_per_query, d.us_per_query, 1)
    xs = np.linspace(0, d.visited_per_query.max(), 50)
    ax.plot(xs, np.polyval(k_, xs), color=STYLE[s]["color"], lw=1, alpha=0.6)
ax.set_xlabel("nodes visited per query"); ax.set_ylabel("μs per query")
ax.set_xlim(left=0); ax.set_ylim(bottom=0)
ax.set_title("Cost per visited node differs by structure", loc="left"); ax.legend()
save(fig, "fig7_time_vs_visited.png")

# 8. 보너스 E: 삽입 순서(무작위 vs 사전순)
fig, axs = plt.subplots(1, 3, figsize=(13, 3.8), sharey=True)
for ax, s in zip(axs, MAIN):
    for ds, lab, ls in [("real_100000", "random order", "-"), ("real_100000_sorted", "sorted order", "--")]:
        d = q[(q.dataset == ds) & (q.structure == s) & (q.k == 10)].sort_values("m")
        st = dict(STYLE[s]); st["ls"] = ls
        ax.errorbar(d.m, d.us_per_query, yerr=[d.us_per_query - d.us_per_query_min, d.us_per_query_max - d.us_per_query],
                    capsize=3, label=lab, **st)
    ax.set_title(s, loc="left"); ax.set_xticks([1, 3, 5, 8]); ax.set_xlabel("prefix length m"); ax.legend(fontsize=8)
axs[0].set_ylabel("μs per query"); axs[0].set_ylim(bottom=0)
fig.suptitle("Exp E. Insertion order (same 100K words, k=10)", x=0.01, ha="left")
save(fig, "fig8_E_insertion_order.png")
print("figures written to", FIG)

# 9. 실험 G: 구현 개선판 (real 100K, k=10) — 같은 실행 안의 비교
vq_path = os.path.join(RES, "variants_queries_summary.csv")
if os.path.exists(vq_path):
    vq = pd.read_csv(vq_path)
    V = [("Trie", "#257de0", None), ("TrieMask", "#6aa8ee", "//"), ("TrieCompact", "#b3d1f6", ".."),
         ("Radix", "#f47230", None), ("RadixBuf", "#f9a877", "//"), ("TST", "#00b894", None)]
    d = vq[vq.dataset == "real_100000"]
    ms = [1, 3, 5, 8]
    x = np.arange(len(ms)); w = 0.13
    fig, ax = plt.subplots(figsize=(10, 4))
    for i, (s, col, hatch) in enumerate(V):
        dd = d[d.structure == s].set_index("m").loc[ms]
        ax.bar(x + (i - 2.5) * w, dd.us_per_query, width=w - 0.015, color=col, hatch=hatch, edgecolor="white",
               linewidth=0, label=s, yerr=[dd.us_per_query - dd.us_per_query_min, dd.us_per_query_max - dd.us_per_query],
               capsize=2, error_kw=dict(lw=0.8))
    ax.set_xticks(x); ax.set_xticklabels([f"m = {m}" for m in ms]); ax.grid(axis="x", visible=False)
    ax.set_ylabel("μs per query"); ax.set_ylim(bottom=0)
    ax.set_title("Exp G. Original vs improved implementations (real 100K, k=10, same run)", loc="left")
    ax.legend(ncol=6, fontsize=8, loc="upper right")
    save(fig, "fig9_G_variants.png")
    print("fig9 written")
