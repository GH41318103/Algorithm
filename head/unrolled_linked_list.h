#pragma once

#include <cstddef>
#include <cstdint>

#include "memory_pool.h"

// 3. 分塊鏈結串列：每個節點內含一個小型陣列，折衷連續性與指標開銷。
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
    struct alignas(64) Node {
        Node* next;
        std::size_t count;
        std::int64_t values[kBlockCapacity];
    };
    static_assert(sizeof(Node) == 128, "節點應佔兩條 cache line");

    MemoryPool pool_;
    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    std::size_t size_ = 0;
};
