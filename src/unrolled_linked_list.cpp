#include "unrolled_linked_list.h"

#include <new>

UnrolledLinkedList::UnrolledLinkedList(std::size_t capacity, NodeLayout layout)
    : pool_(sizeof(Node), (capacity + kBlockCapacity - 1) / kBlockCapacity, layout) {}

void UnrolledLinkedList::clear() {
    pool_.reset();
    head_ = nullptr;
    tail_ = nullptr;
    size_ = 0;
}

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

std::uint64_t UnrolledLinkedList::sum() const {
    std::uint64_t total = 0;
    for (const Node* node = head_; node != nullptr; node = node->next) {
        for (std::size_t i = 0; i < node->count; ++i) {
            total += static_cast<std::uint64_t>(node->values[i]);
        }
    }
    return total;
}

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
