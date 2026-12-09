#!/usr/bin/env python3
"""캐시 미스 측정: valgrind callgrind의 캐시 시뮬레이터로 질의 단계만 집계한다.

캐시 모델은 실험 VM에 맞춘다 (lscpu):
  D1 = 48 KiB, 12-way, 64 B 라인 (코어당 L1 데이터 캐시)
  LL = 2 MiB, 16-way, 64 B 라인  (코어당 L2 캐시. callgrind는 두 단계만 모델링하므로
                                  "LL 미스" = "L2에서 못 찾아 L3 이하로 간 읽기"로 해석한다)
각 조건에서 질의 1,000개를 워밍업으로 한 번 돌린 뒤, 두 번째 실행만 집계한다.
결과: results/cache.csv (질의당 명령어 수, L1 읽기 미스, L2 읽기 미스)

필요: valgrind (apt install valgrind), g++
실행: python3 scripts/cache_sim.py        (약 5분)
"""
import os
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
D = os.path.join(ROOT, "data", "generated")
BIN = os.path.join(ROOT, "cachebench")
STRUCTS = ["Trie", "Radix", "TST", "SortedArray"]
K = 10

conds = []
for n in [1000, 10000, 50000, 100000]:
    conds.append((f"real_{n}", f"real_{n}", 3))
for m in [1, 5, 8]:
    conds.append(("real_100000", "real_100000", m))
for ds in ["shared_100000", "random_100000"]:
    conds.append((ds, ds, 3))
for m in [1, 3]:
    conds.append(("real_100000_sorted", "real_100000", m))


def run(job):
    ds, qds, m, st = job
    out = f"/tmp/cg_{ds}_{m}_{st}.out"
    cmd = ["valgrind", "--tool=callgrind", "--cache-sim=yes",
           "--I1=32768,8,64", "--D1=49152,12,64", "--LL=2097152,16,64",
           "--toggle-collect=*run_queries*", f"--callgrind-out-file={out}",
           BIN, st, os.path.join(D, f"{ds}.txt"), os.path.join(D, f"q_{qds}_m{m}.txt"), str(K)]
    subprocess.run(cmd, check=True, capture_output=True)
    ann = subprocess.run(["callgrind_annotate", out], check=True, capture_output=True, text=True).stdout
    names = re.search(r"^Events recorded:\s+(.+)$", ann, re.M).group(1).split()
    tot = re.search(r"^(.+?)PROGRAM TOTALS", ann, re.M).group(1)
    # 값이 0인 이벤트는 "." 으로 표시된다
    vals = [int(n.replace(",", "")) if n else 0 for n, _ in re.findall(r"([\d,]+) \([\d.]+%\)|(\.)", tot)]
    ev = dict(zip(names, vals))
    os.remove(out)
    q = 1000
    return (ds, st, m, ev["Ir"] / q, ev["Dr"] / q, ev["D1mr"] / q, ev["DLmr"] / q)


if __name__ == "__main__":
    subprocess.run(["g++", "-O2", "-g", "-std=c++17", "-o", BIN, os.path.join(ROOT, "src", "cachebench.cpp")], check=True)
    jobs = [(ds, qds, m, st) for ds, qds, m in conds for st in STRUCTS]
    # 실험 G의 개선판: real 100K의 m = 1, 3, 8
    jobs += [("real_100000", "real_100000", m, st) for m in (1, 3, 8) for st in ["TrieMask", "TrieCompact", "RadixBuf"]]
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 1) as ex:
        rows = list(ex.map(run, jobs))
    path = os.path.join(ROOT, "results", "cache.csv")
    with open(path, "w") as f:
        f.write("dataset,structure,m,k,instr_per_query,data_reads_per_query,l1_read_miss_per_query,l2_read_miss_per_query\n")
        for ds, st, m, ir, dr, d1, ll in rows:
            f.write(f"{ds},{st},{m},{K},{ir:.1f},{dr:.1f},{d1:.2f},{ll:.2f}\n")
    print(f"wrote {path} ({len(rows)} rows)")
