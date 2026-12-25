#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// 6. 已排序陣列 + 二分搜尋。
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
