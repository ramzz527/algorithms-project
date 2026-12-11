#!/usr/bin/env python3
"""캐시 미스 측정: valgrind callgrind의 캐시 시뮬레이터로 질의 단계만 집계한다.

캐시 크기는 측정한 컴퓨터에 맞춘다(lscpu). 기본값은 보고서의 측정 PC(Intel Core i5-1340P, P코어 기준):
  D1 = 48 KiB, 12-way, 64 B 라인   (코어당 L1 데이터 캐시)
  L2 = 1.25 MiB, 10-way, 64 B 라인 (코어당 L2 캐시)
  L3 = 12 MiB, 12-way, 64 B 라인   (공유 L3 캐시)
callgrind는 L1과 마지막 단계(LL) 두 단계만 모델링하므로, 조건마다 두 번 실행한다.
  1회차 LL = L2 크기 → "L2 미스" (L2에서 못 찾아 L3 이하로 간 읽기)
  2회차 LL = L3 크기 → "L3 미스" (L3에서도 못 찾아 메인 메모리까지 간 읽기)
각 조건에서 질의 1,000개를 워밍업으로 한 번 돌린 뒤, 두 번째 실행만 집계한다.
결과: results/cache.csv (질의당 명령어 수, 데이터 읽기 수, L1·L2·L3 읽기 미스)

필요: valgrind (apt install valgrind), g++
실행: python3 scripts/cache_sim.py                 (i5-1340P 기준)
      python3 scripts/cache_sim.py --machine vm    (이전 클라우드 VM: L2 2 MiB, L3 260 MiB를 256 MiB로 근사)
      python3 scripts/cache_sim.py --l2 2097152,16,64 --l3 ...   (직접 지정: 크기 바이트,연관도,라인)
"""
import argparse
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


MACHINES = {
    "i5-1340p": dict(d1="49152,12,64", l2="1310720,10,64", l3="12582912,12,64"),
    "vm": dict(d1="49152,12,64", l2="2097152,16,64", l3="268435456,16,64"),  # 260 MiB는 집합 수가 2의 거듭제곱이 아니라 256 MiB로 근사
}
CFG = dict(MACHINES["i5-1340p"])


def sim(ds, qds, m, st, ll, tag):
    out = f"/tmp/cg_{ds}_{m}_{st}_{tag}.out"
    cmd = ["valgrind", "--tool=callgrind", "--cache-sim=yes",
           "--I1=32768,8,64", f"--D1={CFG['d1']}", f"--LL={ll}",
           "--toggle-collect=*run_queries*", f"--callgrind-out-file={out}",
           BIN, st, os.path.join(D, f"{ds}.txt"), os.path.join(D, f"q_{qds}_m{m}.txt"), str(K)]
    subprocess.run(cmd, check=True, capture_output=True)
    ann = subprocess.run(["callgrind_annotate", out], check=True, capture_output=True, text=True).stdout
    names = re.search(r"^Events recorded:\s+(.+)$", ann, re.M).group(1).split()
    tot = re.search(r"^(.+?)PROGRAM TOTALS", ann, re.M).group(1)
    # 값이 0인 이벤트는 "." 으로 표시된다
    vals = [int(n.replace(",", "")) if n else 0 for n, _ in re.findall(r"([\d,]+) \([\d.]+%\)|(\.)", tot)]
    os.remove(out)
    return dict(zip(names, vals))


def run(job):
    ds, qds, m, st = job
    e2 = sim(ds, qds, m, st, CFG["l2"], "l2")
    e3 = sim(ds, qds, m, st, CFG["l3"], "l3")
    q = 1000
    return (ds, st, m, e2["Ir"] / q, e2["Dr"] / q, e2["D1mr"] / q, e2["DLmr"] / q, e3["DLmr"] / q)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--machine", choices=sorted(MACHINES), default="i5-1340p")
    ap.add_argument("--d1"); ap.add_argument("--l2"); ap.add_argument("--l3")
    ap.add_argument("--jobs", type=int, default=min(4, os.cpu_count() or 1),
                    help="동시에 돌릴 valgrind 수 (하나당 메모리 약 0.5~1 GB)")
    a = ap.parse_args()
    CFG.update(MACHINES[a.machine])
    for key in ("d1", "l2", "l3"):
        if getattr(a, key):
            CFG[key] = getattr(a, key)
    print("cache model:", CFG)
    subprocess.run(["g++", "-O2", "-g", "-std=c++17", "-o", BIN, os.path.join(ROOT, "src", "cachebench.cpp")], check=True)
    jobs = [(ds, qds, m, st) for ds, qds, m in conds for st in STRUCTS]
    # 실험 G의 개선판: real 100K의 m = 1, 3, 8
    jobs += [("real_100000", "real_100000", m, st) for m in (1, 3, 8) for st in ["TrieMask", "TrieCompact", "RadixBuf"]]
    with ThreadPoolExecutor(max_workers=a.jobs) as ex:
        rows = list(ex.map(run, jobs))
    path = os.path.join(ROOT, "results", "cache.csv")
    with open(path, "w") as f:
        f.write("dataset,structure,m,k,instr_per_query,data_reads_per_query,l1_read_miss_per_query,l2_read_miss_per_query,l3_read_miss_per_query\n")
        for ds, st, m, ir, dr, d1, l2, l3 in rows:
            f.write(f"{ds},{st},{m},{K},{ir:.1f},{dr:.1f},{d1:.2f},{l2:.2f},{l3:.2f}\n")
    print(f"wrote {path} ({len(rows)} rows)")
