#pragma once

#include <cstddef>
#include <cstdint>

#include "memory_pool.h"

// 2. 單向鏈結串列：每個節點存放一個元素，以指標相連。
class LinkedList {
public:
    explicit LinkedList(std::size_t capacity, NodeLayout layout = NodeLayout::Sequential);

    void clear();
    void push_back(std::int64_t value);

    std::uint64_t sum() const;                 // 完整走訪
    bool contains(std::int64_t value) const;   // 線性搜尋

    std::size_t size() const { return size_; }
    std::size_t memory_bytes() const { return pool_.used_bytes(); }

private:
    struct Node {
        std::int64_t value;
        Node* next;
    };

    MemoryPool pool_;
    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    std::size_t size_ = 0;
};
