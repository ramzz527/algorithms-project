// 구현 공정성 확인용 개선판 (실험 G)
//   TrieMask    : Trie와 노드 배치는 같고(child[26]), 자식 존재 비트마스크를 추가해 collect가 빈 칸을 건너뛴다.
//                 → "26칸을 모두 확인하는 비용"만 떼어 낸다.
//   TrieCompact : 비트마스크 + 실제 자식만 담는 배열(필요한 만큼만 할당). 노드 크기 자체를 줄인다(발전 방향 1).
//   RadixBuf    : RadixTree와 같고, complete에서 substr·임시 문자열을 만들지 않고 버퍼 하나를 재사용한다(발전 방향 2).
// 공통 인터페이스는 structures.hpp와 같다.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// ------------------------------------------------------------ TrieMask
class TrieMask {
    struct Node {
        Node* child[26] = {};
        uint32_t mask = 0;  // bit c = child[c] 존재
        bool end = false;
    };
    Node* root_;
    size_t nodes_ = 1;

    void collect(const Node* n, std::string& buf, size_t k, std::vector<std::string>& out) {
        ++visited;
        if (n->end) out.push_back(buf);
        for (uint32_t m = n->mask; m && out.size() < k; m &= m - 1) {
            int c = __builtin_ctz(m);  // 가장 낮은 비트 = 사전순으로 다음 자식
            buf.push_back(char('a' + c));
            collect(n->child[c], buf, k, out);
            buf.pop_back();
        }
    }
    static void destroy(Node* n) {
        for (Node* c : n->child) if (c) destroy(c);
        delete n;
    }

public:
    uint64_t visited = 0;
    TrieMask() : root_(new Node) {}
    ~TrieMask() { destroy(root_); }
    TrieMask(const TrieMask&) = delete;
    TrieMask& operator=(const TrieMask&) = delete;

    void insert(const std::string& w) {
        if (w.empty() || !valid_word(w)) return;
        Node* n = root_;
        for (char ch : w) {
            int c = ch - 'a';
            if (!n->child[c]) { n->child[c] = new Node; n->mask |= 1u << c; ++nodes_; }
            n = n->child[c];
        }
        n->end = true;
    }
    void complete(const std::string& p, size_t k, std::vector<std::string>& out) {
        out.clear();
        if (k == 0 || !valid_word(p)) return;
        const Node* n = root_;
        for (char ch : p) {
            ++visited;
            n = n->child[ch - 'a'];
            if (!n) return;
        }
        std::string buf = p;
        collect(n, buf, k, out);
    }
    size_t node_count() const { return nodes_; }
};

// --------------------------------------------------------- TrieCompact
class TrieCompact {
    struct Node {
        uint32_t mask = 0;   // 존재하는 자식 글자
        bool end = false;
        Node** kids = nullptr;  // popcount(mask)개, 글자 순
    };
    Node* root_;
    size_t nodes_ = 1;

    static int rank(uint32_t mask, int c) { return __builtin_popcount(mask & ((1u << c) - 1)); }

    void collect(const Node* n, std::string& buf, size_t k, std::vector<std::string>& out) {
        ++visited;
        if (n->end) out.push_back(buf);
        int i = 0;
        for (uint32_t m = n->mask; m && out.size() < k; m &= m - 1, ++i) {
            buf.push_back(char('a' + __builtin_ctz(m)));
            collect(n->kids[i], buf, k, out);
            buf.pop_back();
        }
    }
    static void destroy(Node* n) {
        int cnt = __builtin_popcount(n->mask);
        for (int i = 0; i < cnt; ++i) destroy(n->kids[i]);
        delete[] n->kids;
        delete n;
    }

public:
    uint64_t visited = 0;
    TrieCompact() : root_(new Node) {}
    ~TrieCompact() { destroy(root_); }
    TrieCompact(const TrieCompact&) = delete;
    TrieCompact& operator=(const TrieCompact&) = delete;

    void insert(const std::string& w) {
        if (w.empty() || !valid_word(w)) return;
        Node* n = root_;
        for (char ch : w) {
            int c = ch - 'a';
            int r = rank(n->mask, c);
            if (!(n->mask >> c & 1)) {
                int cnt = __builtin_popcount(n->mask);
                Node** nk = new Node*[cnt + 1];  // 자식 배열을 정확한 크기로 다시 만든다
                if (cnt) {
                    std::memcpy(nk, n->kids, sizeof(Node*) * r);
                    std::memcpy(nk + r + 1, n->kids + r, sizeof(Node*) * (cnt - r));
                }
                nk[r] = new Node;
                ++nodes_;
                delete[] n->kids;
                n->kids = nk;
                n->mask |= 1u << c;
            }
            n = n->kids[r];
        }
        n->end = true;
    }
    void complete(const std::string& p, size_t k, std::vector<std::string>& out) {
        out.clear();
        if (k == 0 || !valid_word(p)) return;
        const Node* n = root_;
        for (char ch : p) {
            ++visited;
            int c = ch - 'a';
            if (!(n->mask >> c & 1)) return;
            n = n->kids[rank(n->mask, c)];
        }
        std::string buf = p;
        collect(n, buf, k, out);
    }
    size_t node_count() const { return nodes_; }
};

// ------------------------------------------------------------ RadixBuf
class RadixBuf {
    struct Node {
        std::string label;
        bool end = false;
        std::vector<Node*> kids;
    };
    Node* root_;
    size_t nodes_ = 1;
    std::string buf_;  // complete에서 재사용하는 버퍼

    static Node* find_child(Node* n, char c, size_t* pos) {
        auto it = std::lower_bound(n->kids.begin(), n->kids.end(), c,
                                   [](const Node* a, char ch) { return a->label[0] < ch; });
        *pos = size_t(it - n->kids.begin());
        return (it != n->kids.end() && (*it)->label[0] == c) ? *it : nullptr;
    }
    void collect(const Node* n, size_t k, std::vector<std::string>& out) {
        ++visited;
        if (n->end) out.push_back(buf_);
        for (const Node* c : n->kids) {
            if (out.size() >= k) break;
            buf_.append(c->label);
            collect(c, k, out);
            buf_.resize(buf_.size() - c->label.size());
        }
    }
    static void destroy(Node* n) {
        for (Node* c : n->kids) destroy(c);
        delete n;
    }

public:
    uint64_t visited = 0;
    RadixBuf() : root_(new Node) { buf_.reserve(64); }
    ~RadixBuf() { destroy(root_); }
    RadixBuf(const RadixBuf&) = delete;
    RadixBuf& operator=(const RadixBuf&) = delete;

    void insert(const std::string& w) {  // RadixTree::insert와 같다
        if (w.empty() || !valid_word(w)) return;
        Node* n = root_;
        size_t i = 0;
        while (true) {
            if (i == w.size()) { n->end = true; return; }
            size_t pos;
            Node* c = find_child(n, w[i], &pos);
            if (!c) {
                Node* leaf = new Node;
                leaf->label = w.substr(i);
                leaf->end = true;
                n->kids.insert(n->kids.begin() + pos, leaf);
                ++nodes_;
                return;
            }
            const std::string& L = c->label;
            size_t j = 0;
            while (j < L.size() && i + j < w.size() && L[j] == w[i + j]) ++j;
            if (j == L.size()) { n = c; i += j; continue; }
            Node* mid = new Node;
            ++nodes_;
            mid->label = L.substr(0, j);
            c->label = L.substr(j);
            mid->kids.push_back(c);
            n->kids[pos] = mid;
            n = mid;
            i += j;
        }
    }
    void complete(const std::string& p, size_t k, std::vector<std::string>& out) {
        out.clear();
        if (k == 0 || !valid_word(p)) return;
        Node* n = root_;
        size_t i = 0;
        while (i < p.size()) {
            ++visited;
            size_t pos;
            Node* c = find_child(n, p[i], &pos);
            if (!c) return;
            const std::string& L = c->label;
            size_t j = 0;
            while (j < L.size() && i + j < p.size() && L[j] == p[i + j]) ++j;
            if (i + j == p.size()) {
                buf_.assign(p, 0, i);  // 새 문자열을 만들지 않고 버퍼를 덮어쓴다
                buf_.append(L);
                collect(c, k, out);
                return;
            }
            if (j < L.size()) return;
            n = c;
            i += j;
        }
        buf_.assign(p);
        collect(n, k, out);
    }
    size_t node_count() const { return nodes_; }
};
