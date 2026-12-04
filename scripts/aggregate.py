#!/usr/bin/env python3
"""results/run*/ 의 CSV를 모아 조건별 중앙값·최솟값·최댓값을 계산한다."""
import glob
import os

import pandas as pd

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RES = os.path.join(ROOT, "results")


def agg(name, keys, timed):
    files = sorted(glob.glob(os.path.join(RES, "run*", name)))
    if not files:
        raise SystemExit(f"no {name} under results/run*/")
    df = pd.concat([pd.read_csv(f).assign(run=i) for i, f in enumerate(files)])
    g = df.groupby(keys, sort=False)
    out = g.median(numeric_only=True).drop(columns="run")
    for c in timed:
        out[c + "_min"] = g[c].min()
        out[c + "_max"] = g[c].max()
    out = out.reset_index()
    out.to_csv(os.path.join(RES, name.replace(".csv", "_summary.csv")), index=False)
    print(f"{name}: {len(files)} runs -> {len(out)} rows")
    return out


if __name__ == "__main__":
    q = agg("queries.csv", ["dataset", "structure", "m", "k"], ["us_per_query"])
    if q["mismatches"].max() > 0:
        raise SystemExit("correctness mismatch found!")
    agg("build.csv", ["dataset", "structure"], ["build_ms", "extra_insert_us"])
