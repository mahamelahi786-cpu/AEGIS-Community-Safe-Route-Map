#pragma once
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

// Skip list ordered by the key (time, seq). Used as the time index of events.
// Expected O(log n) search and insert. Level 0 holds every entry in order.
class SkipList {
    static const int MAX_LEVEL = 16;
    struct Node {
        int64_t t;
        uint32_t seq;
        std::vector<Node*> next;
        Node(int64_t time, uint32_t s, int levels) : t(time), seq(s), next(levels, nullptr) {}
    };

public:
    SkipList() : head_(new Node(0, 0, MAX_LEVEL)), level_(1), size_(0), rng_(12345) {}
    ~SkipList() {
        Node* p = head_;
        while (p) {
            Node* next = p->next[0];
            delete p;
            p = next;
        }
    }
    SkipList(const SkipList&) = delete;
    SkipList& operator=(const SkipList&) = delete;

    size_t size() const { return size_; }

    // Adds (t, seq). Returns false if exactly this key is already there.
    bool insert(int64_t t, uint32_t seq) {
        Node* update[MAX_LEVEL];
        Node* x = head_;
        for (int i = level_ - 1; i >= 0; i--) {
            while (x->next[i] && less(x->next[i]->t, x->next[i]->seq, t, seq)) x = x->next[i];
            update[i] = x;
        }
        Node* cand = x->next[0];
        if (cand && cand->t == t && cand->seq == seq) return false;
        int lv = randomLevel();
        if (lv > level_) {
            for (int i = level_; i < lv; i++) update[i] = head_;
            level_ = lv;
        }
        Node* n = new Node(t, seq, lv);
        for (int i = 0; i < lv; i++) {
            n->next[i] = update[i]->next[i];
            update[i]->next[i] = n;
        }
        size_++;
        return true;
    }

    // Floor search: the last entry whose time is <= t (largest seq among equal times).
    bool floor(int64_t t, int64_t& outTime, uint32_t& outSeq) const {
        const Node* x = head_;
        for (int i = level_ - 1; i >= 0; i--)
            while (x->next[i] && x->next[i]->t <= t) x = x->next[i];
        if (x == head_) return false;
        outTime = x->t;
        outSeq = x->seq;
        return true;
    }

    // Walks level 0 from the first entry with time >= t. fn returns false to stop.
    template <typename F>
    void forEachFrom(int64_t t, F fn) const {
        const Node* x = head_;
        for (int i = level_ - 1; i >= 0; i--)
            while (x->next[i] && x->next[i]->t < t) x = x->next[i];
        for (x = x->next[0]; x; x = x->next[0])
            if (!fn(x->t, x->seq)) return;
    }

private:
    static bool less(int64_t t1, uint32_t s1, int64_t t2, uint32_t s2) {
        return t1 < t2 || (t1 == t2 && s1 < s2);
    }

    // Each extra level has probability 1/2: the list level grows with log n.
    int randomLevel() {
        int lv = 1;
        while (lv < MAX_LEVEL && (rng_() & 1)) lv++;
        return lv;
    }

    Node* head_;
    int level_;
    size_t size_;
    std::mt19937 rng_;
};
