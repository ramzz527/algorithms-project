// 자동완성 자료구조 벤치마크
// 빌드: make   실행: ./bench  (data/generated 의 파일을 읽어 results/*.csv 를 쓴다)
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <new>
#include <string>
#include <type_traits>
#include <vector>

#include "structures.hpp"

// 메모리 계측: src/memcount.cpp 에서 전역 operator new/delete를 교체해 살아 있는 할당 바이트를 센다.
// 메모리 계측(src/memcount.cpp)은 블록마다 16 B 헤더를 붙여 메모리 배치를 바꾸므로 검색 시간에 영향을 준다.
// 그래서 시간은 계측 없이 빌드한 bench로, 메모리는 계측을 넣어 빌드한 benchmem으로 따로 잰다(scripts/run_all.sh).
extern size_t g_live __attribute__((weak));
static size_t live() { return &g_live ? g_live : 0; }
static bool counting() { return &g_live != nullptr; }

// ------------------------------------------------- 공통 유틸
using Clock = std::chrono::steady_clock;
static const int REPS = 7;
// 질의 1,000개는 1ms 안팎이라 타이머·스케줄링 잡음이 크다. 그래서 한 회차 안에서
// 같은 질의 세트를 INNER번 연속 실행하고 그 총 시간을 (INNER×질의 수)로 나눈다.
static const int INNER = 50;
static volatile size_t g_sink = 0;  // 최적화로 질의가 사라지지 않게 결과 크기를 모은다

static std::vector<std::string> read_lines(const std::string& path) {
    std::ifstream f(path);
    if (!f) { std::cerr << "cannot open " << path << "\n"; std::exit(1); }
    std::vector<std::string> v;
    std::string s;
    while (std::getline(f, s)) if (!s.empty()) v.push_back(s);
    return v;
}
static double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

// 기준 정답: 정렬된 배열 + 이진 탐색 (lower_bound 후 접두사가 맞는 동안 k개)
// 세 자료구조와 비교할 기준선으로도 측정한다(구축 = 복사 후 정렬, 추가 삽입 = 정렬 위치에 끼워 넣기).
struct SortedArray {
    std::vector<std::string> a;
    uint64_t visited = 0;
    void build(const std::vector<std::string>& w) { a = w; std::sort(a.begin(), a.end()); }
    void insert(const std::string& w) {
        auto it = std::lower_bound(a.begin(), a.end(), w);
        if (it == a.end() || *it != w) a.insert(it, w);
    }
    size_t node_count() const { return a.size(); }
    void complete(const std::string& p, size_t k, std::vector<std::string>& out) {
        out.clear();
        auto it = std::lower_bound(a.begin(), a.end(), p);
        for (; it != a.end() && out.size() < k && it->compare(0, p.size(), p) == 0; ++it)
            out.push_back(*it);
    }
};

struct QueryResult { double us_per_query; double visited_per_query; double avg_results; };

// 워밍업 1회 후 7회 반복, 각 회차의 질의당 평균 시간(μs)의 중앙값
template <class S>
QueryResult bench_queries(S& s, const std::vector<std::string>& qs, size_t k) {
    std::vector<std::string> out;
    out.reserve(k);
    for (auto& q : qs) { s.complete(q, k, out); g_sink += out.size(); }  // warmup
    std::vector<double> times;
    uint64_t v0 = s.visited;
    size_t total_results = 0;
    for (int r = 0; r < REPS; ++r) {
        auto t0 = Clock::now();
        for (int in = 0; in < INNER; ++in)
            for (auto& q : qs) { s.complete(q, k, out); total_results += out.size(); }
        auto t1 = Clock::now();
        times.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count() / (double(qs.size()) * INNER));
    }
    g_sink += total_results;
    double nq = double(qs.size()) * REPS * INNER;
    return {median(times), (s.visited - v0) / nq, total_results / nq};
}

// 세 구현의 결과를 기준 정답과 대조. 틀린 질의 수를 돌려준다.
template <class S>
size_t check(S& s, SortedArray& ref, const std::vector<std::string>& qs, size_t k) {
    std::vector<std::string> a, b;
    size_t bad = 0;
    for (auto& q : qs) {
        s.complete(q, k, a);
        ref.complete(q, k, b);
        if (a != b) ++bad;
    }
    return bad;
}

struct BuildResult { double ms; size_t bytes; size_t nodes; double extra_us; size_t extra_bytes; };

// 구축 시간(7회 중앙값), 메모리(바이트), 노드 수, 추가 삽입 1,000회 평균 시간
template <class S>
BuildResult bench_build(const std::vector<std::string>& words, const std::vector<std::string>* extra) {
    std::vector<double> ms, ex;
    size_t bytes = 0, nodes = 0, extra_bytes = 0;
    for (int r = 0; r < REPS + 1; ++r) {  // 첫 회는 워밍업
        size_t before = live();
        auto t0 = Clock::now();
        S* s = new S;
        if constexpr (std::is_same_v<S, SortedArray>) s->build(words);
        else for (auto& w : words) s->insert(w);
        auto t1 = Clock::now();
        size_t after = live();
        nodes = s->node_count();  // 추가 삽입 전 노드 수
        if (extra) {
            auto t2 = Clock::now();
            for (auto& w : *extra) s->insert(w);
            auto t3 = Clock::now();
            if (r) ex.push_back(std::chrono::duration<double, std::micro>(t3 - t2).count() / extra->size());
            extra_bytes = live() - after;
        }
        if (r) ms.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
        bytes = after - before;
        delete s;
    }
    return {median(ms), bytes, nodes, extra ? median(ex) : 0.0, extra_bytes};
}

int main(int argc, char** argv) {
    std::string D = argc > 1 ? argv[1] : "data/generated";
    std::string R = argc > 2 ? argv[2] : "results";
    const std::vector<std::string> datasets = {
        "real_1000", "real_10000", "real_50000", "real_100000",
        "shared_100000", "random_100000", "real_100000_sorted"};
    const int Ms[] = {1, 3, 5, 8};
    const size_t Ks[] = {5, 10, 20};
    auto extra = read_lines(D + "/extra_1000.txt");

    std::ofstream qcsv(R + "/queries.csv"), bcsv(R + "/build.csv");
    if (!qcsv || !bcsv) { std::cerr << "cannot write to " << R << " (folder must exist)\n"; return 1; }
    qcsv << "dataset,structure,m,k,us_per_query,visited_per_query,avg_results,mismatches\n";
    bcsv << "dataset,structure,n,build_ms,bytes,nodes,bytes_per_word,extra_insert_us,extra_bytes,tst_max_depth\n";

    for (const auto& ds : datasets) {
        auto words = read_lines(D + "/" + ds + ".txt");
        std::string qbase = ds == "real_100000_sorted" ? "real_100000" : ds;
        const std::vector<std::string>* ex = ds == "real_100000" ? &extra : nullptr;
        std::cerr << "== " << ds << " (" << words.size() << " words)\n";

        // --- 실험 D: 구축 시간 / 메모리 / 노드 수
        auto bt = bench_build<Trie>(words, ex);
        auto br = bench_build<RadixTree>(words, ex);
        auto bs = bench_build<TST>(words, ex);
        auto ba = bench_build<SortedArray>(words, ex);
        size_t depth;
        { TST t; for (auto& w : words) t.insert(w); depth = t.max_depth(); }
        auto row = [&](const char* name, const BuildResult& b, size_t d) {
            bcsv << ds << ',' << name << ',' << words.size() << ',' << b.ms << ',' << b.bytes << ','
                 << b.nodes << ',' << double(b.bytes) / words.size() << ',' << b.extra_us << ','
                 << b.extra_bytes << ',' << d << '\n';
        };
        row("Trie", bt, 0); row("Radix", br, 0); row("TST", bs, depth); row("SortedArray", ba, 0);
        auto show = [](const char* name, const BuildResult& b) {
            if (counting())
                std::fprintf(stderr, "   %-6s build %7.2f ms  memory %7.2f MiB  nodes %7zu\n", name, b.ms, b.bytes / 1048576.0, b.nodes);
            else
                std::fprintf(stderr, "   %-6s build %7.2f ms  nodes %7zu\n", name, b.ms, b.nodes);
        };
        show("Trie", bt); show("Radix", br); show("TST", bs);

        // --- 실험 A, B, C, E: 질의
        Trie trie; RadixTree radix; TST tst; SortedArray ref;
        for (auto& w : words) { trie.insert(w); radix.insert(w); tst.insert(w); }
        ref.build(words);
        size_t checked = 0, wrong = 0;
        double t_m3[3] = {0, 0, 0};
        for (int m : Ms) {
            auto qs = read_lines(D + "/q_" + qbase + "_m" + std::to_string(m) + ".txt");
            for (size_t k : Ks) {
                // 실험 B(m×k 전체)는 real_100000에서만, 나머지는 k=10만
                if (k != 10 && ds != "real_100000") continue;
                auto emit = [&](const char* name, const QueryResult& r, size_t bad) {
                    qcsv << ds << ',' << name << ',' << m << ',' << k << ',' << r.us_per_query << ','
                         << r.visited_per_query << ',' << r.avg_results << ',' << bad << '\n';
                };
                size_t bt_ = check(trie, ref, qs, k), br_ = check(radix, ref, qs, k), bs_ = check(tst, ref, qs, k);
                if (bt_ || br_ || bs_)
                    std::cerr << "  MISMATCH m=" << m << " k=" << k << ": " << bt_ << ' ' << br_ << ' ' << bs_ << '\n';
                checked += 3 * qs.size(); wrong += bt_ + br_ + bs_;
                auto rt = bench_queries(trie, qs, k), rr = bench_queries(radix, qs, k), rs = bench_queries(tst, qs, k);
                if (m == 3 && k == 10) { t_m3[0] = rt.us_per_query; t_m3[1] = rr.us_per_query; t_m3[2] = rs.us_per_query; }
                emit("Trie", rt, bt_);
                emit("Radix", rr, br_);
                emit("TST", rs, bs_);
                emit("SortedArray", bench_queries(ref, qs, k), 0);
            }
        }
        std::fprintf(stderr, "   query m=3 k=10: Trie %.2f us  Radix %.2f us  TST %.2f us\n", t_m3[0], t_m3[1], t_m3[2]);
        std::fprintf(stderr, "   correctness: %zu / %zu results match reference%s\n", checked - wrong, checked, wrong ? "  <-- MISMATCH" : "  OK");
    }
    std::cerr << "done (sink=" << g_sink << ")\n";
    return 0;
}
