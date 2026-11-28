#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace benchmark {

inline volatile std::uint64_t checksumSink = 0;

inline std::uint64_t arrayTraversal(const std::vector<int>& data) {
    std::uint64_t sum = 0;
    for (int value : data) sum += static_cast<unsigned int>(value);
    checksumSink = sum;
    return sum;
}

struct LinkedNode {
    int value;
    LinkedNode* next;
};

inline std::uint64_t linkedListTraversal(const std::vector<int>& data) {
    std::vector<LinkedNode> pool(data.size());
    LinkedNode* head = data.empty() ? nullptr : &pool[0];
    for (std::size_t i = 0; i < data.size(); ++i) {
        pool[i].value = data[i];
        pool[i].next = i + 1 < data.size() ? &pool[i + 1] : nullptr;
    }
    std::uint64_t sum = 0;
    for (LinkedNode* node = head; node; node = node->next) {
        sum += static_cast<unsigned int>(node->value);
    }
    checksumSink = sum;
    return sum;
}

struct UnrolledBlock {
    static constexpr std::size_t Capacity = 64;
    int values[Capacity];
    std::size_t count = 0;
    UnrolledBlock* next = nullptr;
};

inline std::uint64_t unrolledListTraversal(const std::vector<int>& data) {
    if (data.empty()) return 0;
    const std::size_t blockCount =
        (data.size() + UnrolledBlock::Capacity - 1) / UnrolledBlock::Capacity;
    std::vector<UnrolledBlock> blocks(blockCount);
    for (std::size_t i = 0; i < blockCount; ++i) {
        blocks[i].next = i + 1 < blockCount ? &blocks[i + 1] : nullptr;
        const std::size_t begin = i * UnrolledBlock::Capacity;
        const std::size_t end = std::min(begin + UnrolledBlock::Capacity, data.size());
        blocks[i].count = end - begin;
        for (std::size_t j = begin; j < end; ++j) {
            blocks[i].values[j - begin] = data[j];
        }
    }
    std::uint64_t sum = 0;
    for (UnrolledBlock* block = &blocks[0]; block; block = block->next) {
        for (std::size_t i = 0; i < block->count; ++i) {
            sum += static_cast<unsigned int>(block->values[i]);
        }
    }
    checksumSink = sum;
    return sum;
}

class RedBlackTree {
private:
    enum Color { Red, Black };
    struct Node {
        int value;
        Color color;
        Node* left;
        Node* right;
        Node* parent;
        explicit Node(int v) : value(v), color(Red), left(nullptr), right(nullptr), parent(nullptr) {}
    };
    Node* root_ = nullptr;

    void rotateLeft(Node* node) {
        Node* right = node->right;
        node->right = right->left;
        if (right->left) right->left->parent = node;
        right->parent = node->parent;
        if (!node->parent) root_ = right;
        else if (node == node->parent->left) node->parent->left = right;
        else node->parent->right = right;
        right->left = node;
        node->parent = right;
    }

    void rotateRight(Node* node) {
        Node* left = node->left;
        node->left = left->right;
        if (left->right) left->right->parent = node;
        left->parent = node->parent;
        if (!node->parent) root_ = left;
        else if (node == node->parent->left) node->parent->left = left;
        else node->parent->right = left;
        left->right = node;
        node->parent = left;
    }

    void fixInsert(Node* node) {
        while (node != root_ && node->parent->color == Red) {
            Node* parent = node->parent;
            Node* grandparent = parent->parent;
            if (parent == grandparent->left) {
                Node* uncle = grandparent->right;
                if (uncle && uncle->color == Red) {
                    parent->color = Black;
                    uncle->color = Black;
                    grandparent->color = Red;
                    node = grandparent;
                } else {
                    if (node == parent->right) {
                        node = parent;
                        rotateLeft(node);
                        parent = node->parent;
                        grandparent = parent ? parent->parent : nullptr;
                    }
                    parent->color = Black;
                    if (grandparent) {
                        grandparent->color = Red;
                        rotateRight(grandparent);
                    }
                }
            } else {
                Node* uncle = grandparent->left;
                if (uncle && uncle->color == Red) {
                    parent->color = Black;
                    uncle->color = Black;
                    grandparent->color = Red;
                    node = grandparent;
                } else {
                    if (node == parent->left) {
                        node = parent;
                        rotateRight(node);
                        parent = node->parent;
                        grandparent = parent ? parent->parent : nullptr;
                    }
                    parent->color = Black;
                    if (grandparent) {
                        grandparent->color = Red;
                        rotateLeft(grandparent);
                    }
                }
            }
        }
        root_->color = Black;
    }

    void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

public:
    ~RedBlackTree() { destroy(root_); }

    void insert(int value) {
        Node* newNode = new Node(value);
        Node* parent = nullptr;
        Node* current = root_;
        while (current) {
            parent = current;
            if (value < current->value) current = current->left;
            else current = current->right;
        }
        newNode->parent = parent;
        if (!parent) root_ = newNode;
        else if (value < parent->value) parent->left = newNode;
        else parent->right = newNode;
        fixInsert(newNode);
    }

    bool find(int value) const {
        Node* current = root_;
        while (current) {
            if (value == current->value) return true;
            current = value < current->value ? current->left : current->right;
        }
        return false;
    }
};

inline void quickSort(std::vector<int>& data, std::ptrdiff_t low, std::ptrdiff_t high) {
    if (low >= high) return;
    int pivot = data[low + (high - low) / 2];
    std::ptrdiff_t i = low;
    std::ptrdiff_t j = high;
    while (i <= j) {
        while (data[i] < pivot) ++i;
        while (data[j] > pivot) --j;
        if (i <= j) {
            std::swap(data[i], data[j]);
            ++i;
            --j;
        }
    }
    if (low < j) quickSort(data, low, j);
    if (i < high) quickSort(data, i, high);
}

inline void mergeSort(std::vector<int>& data) {
    if (data.size() < 2) return;
    std::vector<int> buffer(data.size());
    for (std::size_t width = 1; width < data.size(); width *= 2) {
        for (std::size_t begin = 0; begin < data.size(); begin += 2 * width) {
            std::size_t middle = std::min(begin + width, data.size());
            std::size_t end = std::min(begin + 2 * width, data.size());
            std::size_t i = begin;
            std::size_t j = middle;
            std::size_t k = begin;
            while (i < middle && j < end) {
                if (data[i] <= data[j]) buffer[k++] = data[i++];
                else buffer[k++] = data[j++];
            }
            while (i < middle) buffer[k++] = data[i++];
            while (j < end) buffer[k++] = data[j++];
        }
        data = buffer;
    }
}

} // namespace benchmark
