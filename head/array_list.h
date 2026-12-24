#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// 1. 陣列：所有元素存放於一塊連續記憶體。
class ArrayList {
public:
    explicit ArrayList(std::size_t capacity);

    void clear() { data_.clear(); }
    void push_back(std::int64_t value) { data_.push_back(value); }

    std::uint64_t sum() const;                 // 完整走訪
    bool contains(std::int64_t value) const;   // 線性搜尋

    std::size_t size() const { return data_.size(); }
    std::size_t memory_bytes() const;

private:
    std::vector<std::int64_t> data_;
};
