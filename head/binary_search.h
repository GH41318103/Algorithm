#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// 6. 已排序陣列 + 二分搜尋。
//
// 運作原理
//   資料先排好順序，每次與中間的元素比較，就能排除一半的範圍。
//
//     找 7：[ 1  3  5  7  9  11  13 ]   中間是 7，不小於 7，答案在此處或左側
//           [ 1  3  5 ]                 中間是 3，小於 7，往右
//                 [ 5 ]                 中間是 5，小於 7，往右
//                    ^                  範圍縮為空，停在 7 的位置，即為答案
//
//   每比較一次範圍減半，100 萬筆約需 20 次，500 萬筆約需 23 次。
//
//   隨機查詢時，「往左或往右」每次的機率各半，CPU 很難預測方向，猜錯就必須捨棄
//   已經先做的工作。改良版 branchless_search 與 eytzinger_search 就是針對這個問題。
//
// 複雜度：查詢 O(log N)、建立 O(N log N)、插入與刪除 O(N)、範圍加總 O(log N + 範圍內的筆數)。
// 空間：每個元素 8 bytes，沒有大量重複鍵時，是搜尋結構中最省的。
// 代價：要維持順序，因此更新成本隨資料量增加。
class SortedArray {
public:
    explicit SortedArray(std::size_t capacity);

    void build(const std::vector<std::int64_t>& values);  // 複製並排序
    bool contains(std::int64_t value) const;              // 二分搜尋

    // 維持有序的插入與刪除，需搬移後方元素，為 O(N)。
    void insert(std::int64_t value);
    bool erase(std::int64_t value);  // 移除一個；不存在則回傳 false
    // 範圍 [low, high] 內所有鍵的總和（重複鍵重複計算，溢位時以 2^64 取餘）。
    std::uint64_t sum_range(std::int64_t low, std::int64_t high) const;

    std::size_t size() const { return data_.size(); }
    std::size_t memory_bytes() const;

private:
    std::vector<std::int64_t> data_;
};

// 在 [data, data + size) 的升序區間中找出第一個 >= value 的位置。
std::size_t binary_search_lower_bound(const std::int64_t* data, std::size_t size,
                                      std::int64_t value);
