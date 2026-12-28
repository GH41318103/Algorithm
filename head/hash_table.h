#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "memory_pool.h"

// 4. 雜湊表：分離鏈結法（separate chaining），負載因子超過 1 時桶數加倍。
// 重複鍵不新增節點，只累加該鍵的出現次數。
//
// 運作原理
//   用雜湊函數把鍵換算成桶的編號，直接到那個桶裡找，不必與其他鍵比較大小。
//
//     鍵 -> hash(鍵) -> 取低位元 -> 桶編號
//
//     buckets_[0] -> [ 鍵 | 次數 | next ] -> [ 鍵 | 次數 | nullptr ]
//     buckets_[1] -> nullptr
//     buckets_[2] -> [ 鍵 | 次數 | nullptr ]
//     ...
//
//   不同的鍵可能落在同一個桶（碰撞），此時以鏈結串列串在一起。
//   負載因子 = 相異鍵數 / 桶數。將它維持在 1 以下，每個桶平均不到一個節點，
//   因此不論資料量多大，查詢平均只需檢查少數幾個節點。
//
// 複雜度：insert、erase、count 平均 O(1)，全部碰撞時最差 O(N)；sum_range 為 O(N + 桶數)。
// 空間：每個相異鍵一個 24 bytes 的節點，另加每個桶 8 bytes 的指標。
// 代價：鍵被打散，不保留大小順序，因此範圍查詢必須掃描全部資料。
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

    // 桶數為 2 的冪次時，「除以桶數取餘數」可以用一次位元 AND 取代，比除法快。
    static constexpr std::size_t kInitialBuckets = 16;  // 必須為 2 的冪次

    // hash 計算 64 位元雜湊值；bucket_index 取出桶編號；rehash 改變桶數並重新分配所有節點。
    static std::uint64_t hash(std::int64_t key);
    std::size_t bucket_index(std::int64_t key) const;
    void rehash(std::size_t new_bucket_count);

    MemoryPool pool_;
    // 每個元素是該桶串列的第一個節點；空桶為 nullptr。
    std::vector<Node*> buckets_;
};
