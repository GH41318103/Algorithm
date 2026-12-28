// 分塊鏈結串列的實作。運作原理見 unrolled_linked_list.h。
#include "unrolled_linked_list.h"

#include <new>

UnrolledLinkedList::UnrolledLinkedList(std::size_t capacity, NodeLayout layout)
    // 所需節點數為 capacity / 14 無條件進位。
    : pool_(sizeof(Node), (capacity + kBlockCapacity - 1) / kBlockCapacity, layout) {}

void UnrolledLinkedList::clear() {
    pool_.reset();
    head_ = nullptr;
    tail_ = nullptr;
    size_ = 0;
}

// 新增元素：尾端節點還有空位就直接放入；沒有節點或已放滿時，才建立新節點。
// 平均每 14 次新增才建立一個節點。
void UnrolledLinkedList::push_back(std::int64_t value) {
    if (tail_ == nullptr || tail_->count == kBlockCapacity) {
        Node* node = new (pool_.allocate()) Node;  // values 刻意不初始化
        node->next = nullptr;
        node->count = 0;
        if (tail_ == nullptr) {
            head_ = node;
        } else {
            tail_->next = node;
        }
        tail_ = node;
    }
    tail_->values[tail_->count++] = value;
    ++size_;
}

// 走訪分成兩層迴圈：外層跟隨指標換節點，內層循序讀取節點內的陣列。
std::uint64_t UnrolledLinkedList::sum() const {
    std::uint64_t total = 0;
    for (const Node* node = head_; node != nullptr; node = node->next) {
        for (std::size_t i = 0; i < node->count; ++i) {
            total += static_cast<std::uint64_t>(node->values[i]);
        }
    }
    return total;
}

// 線性搜尋，走訪方式與 sum() 相同，找到就提早結束。
bool UnrolledLinkedList::contains(std::int64_t value) const {
    for (const Node* node = head_; node != nullptr; node = node->next) {
        for (std::size_t i = 0; i < node->count; ++i) {
            if (node->values[i] == value) {
                return true;
            }
        }
    }
    return false;
}
