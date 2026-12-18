#pragma once
#include <cstddef>
#include <functional>
#include <vector>

// Hash table with separate chaining. When the load factor passes 0.75 the
// bucket array doubles and every node is re-placed with its new index.
template <typename K, typename V, typename H = std::hash<K> >
class HashTable {
    struct Node {
        K key;
        V val;
        Node* next;
        Node(const K& k, const V& v) : key(k), val(v), next(nullptr) {}
    };

public:
    HashTable() : buckets_(8, nullptr), size_(0) {}
    ~HashTable() { clear(); }
    HashTable(const HashTable&) = delete;
    HashTable& operator=(const HashTable&) = delete;

    size_t size() const { return size_; }
    size_t bucketCount() const { return buckets_.size(); }

    // Returns a pointer to the value, or nullptr if the key is missing.
    V* find(const K& k) {
        for (Node* p = buckets_[indexOf(k, buckets_.size())]; p; p = p->next)
            if (p->key == k) return &p->val;
        return nullptr;
    }
    const V* find(const K& k) const {
        for (Node* p = buckets_[indexOf(k, buckets_.size())]; p; p = p->next)
            if (p->key == k) return &p->val;
        return nullptr;
    }

    // Inserts or replaces. Returns true if the key was new.
    bool put(const K& k, const V& v) {
        V* existing = find(k);
        if (existing) {
            *existing = v;
            return false;
        }
        if ((size_ + 1) * 4 > buckets_.size() * 3) rehash(buckets_.size() * 2);
        size_t i = indexOf(k, buckets_.size());
        Node* n = new Node(k, v);
        n->next = buckets_[i];
        buckets_[i] = n;
        size_++;
        return true;
    }

    bool erase(const K& k) {
        size_t i = indexOf(k, buckets_.size());
        Node* prev = nullptr;
        for (Node* p = buckets_[i]; p; prev = p, p = p->next) {
            if (p->key == k) {
                if (prev) prev->next = p->next;
                else buckets_[i] = p->next;
                delete p;
                size_--;
                return true;
            }
        }
        return false;
    }

    void clear() {
        for (size_t i = 0; i < buckets_.size(); i++) {
            Node* p = buckets_[i];
            while (p) {
                Node* next = p->next;
                delete p;
                p = next;
            }
            buckets_[i] = nullptr;
        }
        size_ = 0;
    }

    // Calls f(key, value) for every entry (order is not defined).
    template <typename F>
    void forEach(F f) {
        for (size_t i = 0; i < buckets_.size(); i++)
            for (Node* p = buckets_[i]; p; p = p->next) f(p->key, p->val);
    }

private:
    size_t indexOf(const K& k, size_t n) const { return h_(k) % n; }

    // Every node gets a new index for the new size (not a copy of the old bucket).
    void rehash(size_t newSize) {
        std::vector<Node*> nb(newSize, nullptr);
        for (size_t i = 0; i < buckets_.size(); i++) {
            Node* p = buckets_[i];
            while (p) {
                Node* next = p->next;
                size_t j = indexOf(p->key, newSize);
                p->next = nb[j];
                nb[j] = p;
                p = next;
            }
        }
        buckets_.swap(nb);
    }

    std::vector<Node*> buckets_;
    size_t size_;
    H h_;
};
