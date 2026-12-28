#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// 6b. Eytzinger 排列：將已排序資料改以二元搜尋樹的層序存放，
// 節點 k 的子節點為 2k 與 2k+1。常用的上層集中在少數 cache line，
// 且往下三層的 8 個候選位於同一條 cache line，可以提前預取。
//
// 運作原理
//   以 1 到 7 為例，先想像成一棵平衡的搜尋樹，再由上而下、由左而右存入陣列：
//
//             4               第 1 層
//           /   \             左為 2k，右為 2k+1
//         2       6           第 2 層
//        / \     / \          左邊較小，右邊較大
//       1   3   5   7         第 3 層
//
//     位置       1  2  3  4  5  6  7
//     一般排列   1  2  3  4  5  6  7
//     Eytzinger  4  2  6  1  3  5  7
//
//   搜尋由位置 1 開始：目前的值 < 目標就往右（2k+1），否則往左（2k）。
//
//   好處一：一般排列的前幾次比較分散在整個陣列；這裡則集中在開頭，容易留在快取中。
//   好處二：節點 k 往下三層，必定落在位置 8k 到 8k+7，正好是一條 cache line。
//           因此還不知道會走到哪一個，就能先把這 8 個候選全部載入。
//   好處三：與無分支版相同，以算術決定方向，不需要猜測。
//
// 複雜度：查詢 O(log N)、建立 O(N log N)、空間每個元素 8 bytes。
// 代價：陣列不再依大小排列，無法直接循序讀取一段範圍；資料少時預取沒有幫助。
class EytzingerArray {
public:
    explicit EytzingerArray(std::size_t capacity);

    // 排序後重新排列。過程需要等長的暫存空間，不計入 memory_bytes()。
    void build(const std::vector<std::int64_t>& values);
    bool contains(std::int64_t value) const;

    std::size_t size() const { return size_; }
    std::size_t memory_bytes() const { return (size_ + 1) * sizeof(std::int64_t); }

private:
    // 遞迴填入以 node 為根的子樹；next 為下一個要取用的已排序元素。
    std::size_t fill(std::size_t next, std::size_t node);

    std::vector<std::int64_t> sorted_;   // 建立時的暫存空間
    std::vector<std::int64_t> storage_;  // 多配置一些，讓 tree_ 對齊 cache line
    std::int64_t* tree_ = nullptr;       // 索引由 1 開始
    std::size_t size_ = 0;

public:
    EytzingerArray(const EytzingerArray&) = delete;
    EytzingerArray& operator=(const EytzingerArray&) = delete;
};
