#!/usr/bin/env python3
"""results/run*/ 의 CSV를 모아 조건별 중앙값·최솟값·최댓값을 계산한다."""
import glob
import os

import pandas as pd

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RES = os.path.join(ROOT, "results")


def agg(name, keys, timed, runs="run[0-9]*"):
    files = sorted(glob.glob(os.path.join(RES, runs, name)))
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
    b = agg("build.csv", ["dataset", "structure"], ["build_ms", "extra_insert_us"])
    # 메모리는 계측을 넣은 benchmem 1회 결과(results/runmem)에서 가져온다
    memf = os.path.join(RES, "runmem", "build.csv")
    if os.path.exists(memf):
        mem = pd.read_csv(memf)[["dataset", "structure", "bytes", "bytes_per_word", "extra_bytes"]]
        b = b.drop(columns=["bytes", "bytes_per_word", "extra_bytes"]).merge(mem, on=["dataset", "structure"])
        b.to_csv(os.path.join(RES, "build_summary.csv"), index=False)
    # 실험 G (scripts/run_variants.sh가 results/runG*/ 에 쓴 결과가 있을 때만)
    if glob.glob(os.path.join(RES, "runG*", "variants_queries.csv")):
        v = agg("variants_queries.csv", ["dataset", "structure", "m", "k"], ["us_per_query"], runs="runG[0-9]*")
        if v["mismatches"].max() > 0:
            raise SystemExit("correctness mismatch found in variants!")
        b = agg("variants_build.csv", ["dataset", "structure"], ["build_ms"], runs="runG[0-9]*")
        mem = pd.read_csv(os.path.join(RES, "runGmem", "variants_build.csv"))[["dataset", "structure", "bytes"]]
        b = b.drop(columns="bytes").merge(mem, on=["dataset", "structure"])
        b.to_csv(os.path.join(RES, "variants_build_summary.csv"), index=False)
