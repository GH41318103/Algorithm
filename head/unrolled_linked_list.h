#pragma once

#include <cstddef>
#include <cstdint>

#include "memory_pool.h"

// 3. 分塊鏈結串列：每個節點內含一個小型陣列，折衷連續性與指標開銷。
//
// 運作原理
//   把鏈結串列的節點放大，一個節點存放最多 14 個元素，節點之間仍以指標相連。
//
//     [ next | count | v0 v1 ... v13 ] -> [ next | count | v14 v15 ... v27 ] -> ...
//       <------ 128 bytes ------->
//
//   節點內部像陣列一樣連續，節點之間像串列一樣靈活。
//   走訪 14 個元素只需要跟隨一次指標，因此節點散落時，變慢的幅度比一般串列小得多。
//
// 複雜度：push_back O(1)、sum 與 contains 為 O(N)，指標跳躍次數約為 N/14。
// 空間：每個元素約 9.1 bytes（128 / 14），指標的開銷由 14 個元素分攤。
class UnrolledLinkedList {
public:
    // 14 個元素 + next 指標 + 計數 = 128 bytes，剛好兩條 cache line。
    static constexpr std::size_t kBlockCapacity = 14;

    explicit UnrolledLinkedList(std::size_t capacity,
                                NodeLayout layout = NodeLayout::Sequential);

    void clear();
    void push_back(std::int64_t value);

    std::uint64_t sum() const;                 // 完整走訪
    bool contains(std::int64_t value) const;   // 線性搜尋

    std::size_t size() const { return size_; }
    std::size_t memory_bytes() const { return pool_.used_bytes(); }

private:
    // 對齊 64 bytes，確保每個節點恰好落在兩條 cache line 上，不會跨到第三條。
    struct alignas(64) Node {
        // next 與 count 放在最前面，讀到節點的第一條 cache line 就能得知這兩項資訊。
        Node* next;
        std::size_t count;
        std::int64_t values[kBlockCapacity];
    };
    static_assert(sizeof(Node) == 128, "節點應佔兩條 cache line");

    MemoryPool pool_;
    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    // 全部節點的元素總數。
    std::size_t size_ = 0;
};
