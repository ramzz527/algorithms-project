// 실험 G: 원래 구현과 개선판을 같은 실행 안에서 나란히 측정한다.
// 빌드: make variantbench   실행: ./variantbench data/generated results/runG1
// 측정 방법은 bench.cpp와 같다(워밍업 1회, 7회 중앙값, 회차마다 질의 세트 50번 반복).
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <type_traits>
#include <vector>

#include "structures.hpp"
#include "variants.hpp"

// 메모리 계측(src/memcount.cpp)은 블록마다 16 B 헤더를 붙여 메모리 배치를 바꾸므로 검색 시간에 영향을 준다.
// 그래서 시간은 계측 없이 빌드한 variantbench로, 메모리는 계측을 넣어 빌드한 variantmem으로 따로 잰다.
extern size_t g_live __attribute__((weak));
static size_t live() { return &g_live ? g_live : 0; }

using Clock = std::chrono::steady_clock;
static const int REPS = 7, INNER = 50;
static volatile size_t g_sink = 0;

static std::vector<std::string> read_lines(const std::string& path) {
    std::ifstream f(path);
    if (!f) { std::cerr << "cannot open " << path << "\n"; std::exit(1); }
    std::vector<std::string> v;
    std::string s;
    while (std::getline(f, s)) if (!s.empty()) v.push_back(s);
    return v;
}
static double median(std::vector<double> v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; }

static void reference(const std::vector<std::string>& sorted, const std::string& p, size_t k, std::vector<std::string>& out) {
    out.clear();
    auto it = std::lower_bound(sorted.begin(), sorted.end(), p);
    for (; it != sorted.end() && out.size() < k && it->compare(0, p.size(), p) == 0; ++it) out.push_back(*it);
}

template <class S>
void measure(const char* name, const std::string& ds, const std::vector<std::string>& words,
             const std::vector<std::string>& sorted, const std::string& D, std::ofstream& qcsv, std::ofstream& bcsv) {
    // 구축 시간·메모리
    std::vector<double> ms;
    size_t bytes = 0, nodes = 0;
    for (int r = 0; r < REPS + 1; ++r) {
        size_t before = live();
        auto t0 = Clock::now();
        S* s = new S;
        for (auto& w : words) s->insert(w);
        auto t1 = Clock::now();
        bytes = live() - before;
        nodes = s->node_count();
        if (r) ms.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
        delete s;
    }
    bcsv << ds << ',' << name << ',' << words.size() << ',' << median(ms) << ',' << bytes << ',' << nodes << '\n';

    S s;
    for (auto& w : words) s.insert(w);
    const size_t k = 10;
    std::vector<std::string> out, ref;
    for (int m : {1, 3, 5, 8}) {
        auto qs = read_lines(D + "/q_" + ds + "_m" + std::to_string(m) + ".txt");
        size_t bad = 0;
        for (auto& q : qs) { s.complete(q, k, out); reference(sorted, q, k, ref); if (out != ref) ++bad; }
        for (auto& q : qs) { s.complete(q, k, out); g_sink += out.size(); }  // warmup
        std::vector<double> times;
        uint64_t v0 = s.visited;
        for (int r = 0; r < REPS; ++r) {
            auto t0 = Clock::now();
            for (int in = 0; in < INNER; ++in)
                for (auto& q : qs) { s.complete(q, k, out); g_sink += out.size(); }
            auto t1 = Clock::now();
            times.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count() / (double(qs.size()) * INNER));
        }
        double vq = double(s.visited - v0) / (double(qs.size()) * REPS * INNER);
        qcsv << ds << ',' << name << ',' << m << ',' << k << ',' << median(times) << ',' << vq << ',' << bad << '\n';
        if (bad) std::fprintf(stderr, "  MISMATCH %s %s m=%d: %zu\n", ds.c_str(), name, m, bad);
    }
    std::fprintf(stderr, "   %-11s build %6.1f ms  memory %6.2f MiB\n", name, median(ms), bytes / 1048576.0);
}

int main(int argc, char** argv) {
    std::string D = argc > 1 ? argv[1] : "data/generated";
    std::string R = argc > 2 ? argv[2] : "results";
    std::ofstream qcsv(R + "/variants_queries.csv"), bcsv(R + "/variants_build.csv");
    if (!qcsv || !bcsv) { std::cerr << "cannot write to " << R << " (folder must exist)\n"; return 1; }
    qcsv << "dataset,structure,m,k,us_per_query,visited_per_query,mismatches\n";
    bcsv << "dataset,structure,n,build_ms,bytes,nodes\n";
    for (std::string ds : {"real_100000", "shared_100000", "random_100000"}) {
        auto words = read_lines(D + "/" + ds + ".txt");
        auto sorted = words;
        std::sort(sorted.begin(), sorted.end());
        std::fprintf(stderr, "== %s\n", ds.c_str());
        measure<Trie>("Trie", ds, words, sorted, D, qcsv, bcsv);
        measure<TrieMask>("TrieMask", ds, words, sorted, D, qcsv, bcsv);
        measure<TrieCompact>("TrieCompact", ds, words, sorted, D, qcsv, bcsv);
        measure<RadixTree>("Radix", ds, words, sorted, D, qcsv, bcsv);
        measure<RadixBuf>("RadixBuf", ds, words, sorted, D, qcsv, bcsv);
        measure<TST>("TST", ds, words, sorted, D, qcsv, bcsv);  // 같은 실행 안의 비교 기준
    }
    std::fprintf(stderr, "done (sink=%zu)\n", (size_t)g_sink);
    return 0;
}
