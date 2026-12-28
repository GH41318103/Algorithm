#pragma once

#include <cstddef>
#include <cstdint>

#include "memory_pool.h"

// 5. 紅黑樹：自平衡二元搜尋樹。重複鍵只累加該節點的出現次數。
//
// 運作原理
//   二元搜尋樹：左子樹的鍵都較小，右子樹的鍵都較大，因此每往下一層就能排除一側。
//   一般的搜尋樹遇到已排序的輸入會長成一直線，查詢退化為 O(N)。
//   紅黑樹替節點塗上紅色或黑色，並維持以下性質，使樹不會嚴重傾斜：
//
//     1. 根節點為黑色。
//     2. 紅色節點的子節點必為黑色（不會有兩個紅色相連）。
//     3. 從任一節點往下走到空位置，經過的黑色節點數都相同。
//
//             8黑
//           /     \         左右兩側的黑色節點數相同
//         4紅     12黑
//        /   \              紅色節點 4 的兩個子節點都是黑色
//      2黑   6黑
//
//   由性質 2 與 3 可知，最長的路徑（紅黑交錯）不超過最短路徑（全黑）的兩倍，
//   因此樹高最多約 2 x log2(N)。
//
//   插入或刪除後若違反性質，就以「變色」與「旋轉」修正。旋轉只改變幾個指標，
//   不影響鍵的大小順序：
//
//         x                    y
//        / \     左旋 x       / \       a < x < b < y < c，
//       a   y    ------>     x   c      旋轉前後的順序相同
//          / \   <------    / \         b 由 y 的左側移到 x 的右側
//         b   c  右旋 y    a   b        （右旋為相反的動作）
//
// 複雜度：插入、刪除、查詢都是 O(log N)，最差情況也有保證；
//   範圍加總為 O(log N + 範圍內的鍵數)，因為鍵保有大小順序。
// 空間：每個相異鍵一個 40 bytes 的節點，其中只有 8 bytes 是鍵本身。
// 代價：每往下一層都要跟隨指標，資料放不進快取時，大部分時間花在等待記憶體。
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

    // 調整樹形的輔助函式，都不改變鍵的大小順序。
    void rotate_left(Node* node);
    void rotate_right(Node* node);
    void replace_child(Node* old_child, Node* new_child);
    void fix_after_insert(Node* node);
    void fix_before_erase(Node* node);
    static int black_height(const Node* node);  // 違反性質時回傳 -1

    MemoryPool pool_;
    Node* root_ = nullptr;
};
