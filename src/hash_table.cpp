#include "hash_table.h"

#include <new>

HashTable::HashTable(std::size_t capacity, NodeLayout layout)
    : pool_(sizeof(Node), capacity, layout), buckets_(kInitialBuckets, nullptr) {}

void HashTable::clear() {
    pool_.reset();
    std::vector<Node*>(kInitialBuckets, nullptr).swap(buckets_);
}

// SplitMix64 finalizer：將輸入的每個位元擴散到整個輸出，避免規律鍵值集中碰撞。
std::uint64_t HashTable::hash(std::int64_t key) {
    std::uint64_t x = static_cast<std::uint64_t>(key);
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

std::size_t HashTable::bucket_index(std::int64_t key) const {
    return static_cast<std::size_t>(hash(key)) & (buckets_.size() - 1);
}

void HashTable::insert(std::int64_t key) {
    std::size_t index = bucket_index(key);
    for (Node* node = buckets_[index]; node != nullptr; node = node->next) {
        if (node->key == key) {
            ++node->count;
            return;
        }
    }

    if (unique_size() >= buckets_.size()) {
        rehash(buckets_.size() * 2);
        index = bucket_index(key);
    }
    buckets_[index] = new (pool_.allocate()) Node{key, 1, buckets_[index]};
}

std::size_t HashTable::count(std::int64_t key) const {
    for (const Node* node = buckets_[bucket_index(key)]; node != nullptr; node = node->next) {
        if (node->key == key) {
            return node->count;
        }
    }
    return 0;
}

bool HashTable::erase(std::int64_t key) {
    for (Node** link = &buckets_[bucket_index(key)]; *link != nullptr; link = &(*link)->next) {
        Node* node = *link;
        if (node->key == key) {
            if (--node->count == 0) {
                *link = node->next;
                pool_.deallocate(node);
            }
            return true;
        }
    }
    return false;
}

std::uint64_t HashTable::sum_range(std::int64_t low, std::int64_t high) const {
    std::uint64_t total = 0;
    for (const Node* node : buckets_) {
        for (; node != nullptr; node = node->next) {
            if (low <= node->key && node->key <= high) {
                total += static_cast<std::uint64_t>(node->key) * node->count;
            }
        }
    }
    return total;
}

void HashTable::rehash(std::size_t new_bucket_count) {
    std::vector<Node*> old_buckets(new_bucket_count, nullptr);
    old_buckets.swap(buckets_);
    for (Node* node : old_buckets) {
        while (node != nullptr) {
            Node* next = node->next;
            Node*& bucket = buckets_[bucket_index(node->key)];
            node->next = bucket;
            bucket = node;
            node = next;
        }
    }
}

std::size_t HashTable::memory_bytes() const {
    return pool_.used_bytes() + buckets_.capacity() * sizeof(Node*);
}
