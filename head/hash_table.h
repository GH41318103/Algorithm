#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "memory_pool.h"

// 4. 雜湊表：分離鏈結法（separate chaining），負載因子超過 1 時桶數加倍。
// 重複鍵不新增節點，只累加該鍵的出現次數。
class HashTable {
public:
    explicit HashTable(std::size_t capacity, NodeLayout layout = NodeLayout::Sequential);

    void clear();  // 清空並恢復初始桶數，讓每次建表都包含完整的擴容過程
    void insert(std::int64_t key);
    bool erase(std::int64_t key);  // 移除一個；鍵不存在則回傳 false
    std::size_t count(std::int64_t key) const;  // 鍵的出現次數；不存在則為 0
    bool contains(std::int64_t key) const { return count(key) != 0; }
    // 範圍 [low, high] 內所有鍵的總和（重複鍵重複計算，溢位時以 2^64 取餘）。
    // 雜湊表不保存順序，必須掃描全部節點。
    std::uint64_t sum_range(std::int64_t low, std::int64_t high) const;

    std::size_t unique_size() const { return pool_.used_slots(); }
    std::size_t bucket_count() const { return buckets_.size(); }
    std::size_t memory_bytes() const;

private:
    struct Node {
        std::int64_t key;
        std::size_t count;
        Node* next;
    };

    static constexpr std::size_t kInitialBuckets = 16;  // 必須為 2 的冪次

    static std::uint64_t hash(std::int64_t key);
    std::size_t bucket_index(std::int64_t key) const;
    void rehash(std::size_t new_bucket_count);

    MemoryPool pool_;
    std::vector<Node*> buckets_;
};
