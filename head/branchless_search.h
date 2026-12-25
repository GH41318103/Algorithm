#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// 6a. 無分支二分搜尋：資料排列與 SortedArray 相同，
// 但以算術取代條件跳躍，避免分支預測錯誤。
class BranchlessArray {
public:
    explicit BranchlessArray(std::size_t capacity);

    void build(const std::vector<std::int64_t>& values);  // 複製並排序
    bool contains(std::int64_t value) const;

    std::size_t size() const { return data_.size(); }
    std::size_t memory_bytes() const { return data_.capacity() * sizeof(std::int64_t); }

private:
    std::vector<std::int64_t> data_;
};
