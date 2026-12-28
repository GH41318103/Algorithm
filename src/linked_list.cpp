// 鏈結串列的實作。運作原理見 linked_list.h。
#include "linked_list.h"

#include <new>

LinkedList::LinkedList(std::size_t capacity, NodeLayout layout)
    : pool_(sizeof(Node), capacity, layout) {}

// 節點不需要解構，因此整個記憶體池可以一次歸還，O(1)，不必逐一走訪刪除。
void LinkedList::clear() {
    pool_.reset();
    head_ = nullptr;
    tail_ = nullptr;
    size_ = 0;
}

// 在尾端新增一個節點：
//   1. 由記憶體池取得一個槽位，在該位址直接建立節點（placement new）。
//   2. 串列為空時，新節點就是起點；否則由原本的尾端指向它。
//   3. 更新 tail_，指向新的尾端。
void LinkedList::push_back(std::int64_t value) {
    Node* node = new (pool_.allocate()) Node{value, nullptr};
    if (tail_ == nullptr) {
        head_ = node;
    } else {
        tail_->next = node;
    }
    tail_ = node;
    ++size_;
}

// 走訪：沿著 next 指標前進，直到 nullptr。
// 每一步都要等前一個節點讀進來，才知道下一個節點的位址。
std::uint64_t LinkedList::sum() const {
    std::uint64_t total = 0;
    for (const Node* node = head_; node != nullptr; node = node->next) {
        total += static_cast<std::uint64_t>(node->value);
    }
    return total;
}

// 線性搜尋：與陣列相同的逐一比較，差別只在取得下一個元素的方式。
bool LinkedList::contains(std::int64_t value) const {
    for (const Node* node = head_; node != nullptr; node = node->next) {
        if (node->value == value) {
            return true;
        }
    }
    return false;
}
