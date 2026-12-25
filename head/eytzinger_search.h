#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// 6b. Eytzinger 排列：將已排序資料改以二元搜尋樹的層序存放，
// 節點 k 的子節點為 2k 與 2k+1。常用的上層集中在少數 cache line，
// 且往下三層的 8 個候選位於同一條 cache line，可以提前預取。
class EytzingerArray {
public:
    explicit EytzingerArray(std::size_t capacity);

    // 排序後重新排列。過程需要等長的暫存空間，不計入 memory_bytes()。
    void build(const std::vector<std::int64_t>& values);
    bool contains(std::int64_t value) const;

    std::size_t size() const { return size_; }
    std::size_t memory_bytes() const { return (size_ + 1) * sizeof(std::int64_t); }

private:
    std::size_t fill(std::size_t next, std::size_t node);

    std::vector<std::int64_t> sorted_;   // 建立時的暫存空間
    std::vector<std::int64_t> storage_;  // 多配置一些，讓 tree_ 對齊 cache line
    std::int64_t* tree_ = nullptr;       // 索引由 1 開始
    std::size_t size_ = 0;

public:
    EytzingerArray(const EytzingerArray&) = delete;
    EytzingerArray& operator=(const EytzingerArray&) = delete;
};
