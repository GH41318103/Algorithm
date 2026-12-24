#include "linked_list.h"

#include <new>

LinkedList::LinkedList(std::size_t capacity, NodeLayout layout)
    : pool_(sizeof(Node), capacity, layout) {}

void LinkedList::clear() {
    pool_.reset();
    head_ = nullptr;
    tail_ = nullptr;
    size_ = 0;
}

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

std::uint64_t LinkedList::sum() const {
    std::uint64_t total = 0;
    for (const Node* node = head_; node != nullptr; node = node->next) {
        total += static_cast<std::uint64_t>(node->value);
    }
    return total;
}

bool LinkedList::contains(std::int64_t value) const {
    for (const Node* node = head_; node != nullptr; node = node->next) {
        if (node->value == value) {
            return true;
        }
    }
    return false;
}
