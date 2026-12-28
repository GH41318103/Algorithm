#pragma once

#include <cstddef>
#include <cstdint>

#include "memory_pool.h"

// 2. 單向鏈結串列：每個節點存放一個元素，以指標相連。
//
// 運作原理
//   每個節點記錄自己的值與下一個節點的位址，讀完一個節點才知道下一個在哪裡。
//
//     head_ -> [ v0 | next ] -> [ v1 | next ] -> [ v2 | nullptr ] <- tail_
//
//   節點可以位於記憶體的任何地方，因此插入時只要改指標，不必搬移其他元素；
//   但走訪時必須「讀到指標，才能讀下一筆」，CPU 無法同時處理多個節點。
//   節點散落時，每一步都可能是一次快取未命中，速度會遠低於陣列。
//   建構時的 layout 可在「相鄰」與「散落」之間切換，用來量測這項影響。
//
// 複雜度：push_back O(1)（以 tail_ 直接接在尾端）、sum 與 contains 為 O(N)。
// 空間：每個節點 16 bytes（值 8 + 指標 8），是陣列的兩倍。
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

    // 節點的記憶體來源，預先配置好，計時期間不會呼叫作業系統。
    MemoryPool pool_;
    // head_ 是走訪的起點；tail_ 讓新增元素不必從頭走到尾。
    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    std::size_t size_ = 0;
};
