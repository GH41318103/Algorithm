#pragma once

#include <cstddef>
#include <cstdint>

#include "memory_pool.h"

// 5. 紅黑樹：自平衡二元搜尋樹。重複鍵只累加該節點的出現次數。
class RedBlackTree {
public:
    explicit RedBlackTree(std::size_t capacity, NodeLayout layout = NodeLayout::Sequential);

    void clear();
    void insert(std::int64_t key);
    bool erase(std::int64_t key);  // 移除一個；鍵不存在則回傳 false
    std::size_t count(std::int64_t key) const;  // 鍵的出現次數；不存在則為 0
    bool contains(std::int64_t key) const { return count(key) != 0; }
    // 範圍 [low, high] 內所有鍵的總和（重複鍵重複計算，溢位時以 2^64 取餘）。
    std::uint64_t sum_range(std::int64_t low, std::int64_t high) const;

    std::size_t unique_size() const { return pool_.used_slots(); }
    std::size_t memory_bytes() const { return pool_.used_bytes(); }

    // 檢查所有紅黑樹性質（供測試使用）。
    bool is_valid() const;

private:
    enum class Color : std::uint32_t { Red, Black };

    struct Node {
        std::int64_t key;
        Node* parent;
        Node* left;
        Node* right;
        std::uint32_t count;
        Color color;
    };

    void rotate_left(Node* node);
    void rotate_right(Node* node);
    void replace_child(Node* old_child, Node* new_child);
    void fix_after_insert(Node* node);
    void fix_before_erase(Node* node);
    static int black_height(const Node* node);  // 違反性質時回傳 -1

    MemoryPool pool_;
    Node* root_ = nullptr;
};
