#include "binary_search.h"

#include <algorithm>

SortedArray::SortedArray(std::size_t capacity) {
    data_.resize(capacity);  // 預先觸碰分頁
    data_.clear();
}

void SortedArray::build(const std::vector<std::int64_t>& values) {
    // 建表是搜尋的前置作業，因此使用 std::sort，不混入本專案自製排序的特性。
    data_.assign(values.begin(), values.end());
    std::sort(data_.begin(), data_.end());
}

std::size_t binary_search_lower_bound(const std::int64_t* data, std::size_t size,
                                      std::int64_t value) {
    std::size_t low = 0;
    std::size_t high = size;
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2;
        if (data[middle] < value) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return low;
}

bool SortedArray::contains(std::int64_t value) const {
    const std::size_t index = binary_search_lower_bound(data_.data(), data_.size(), value);
    return index < data_.size() && data_[index] == value;
}

std::size_t SortedArray::memory_bytes() const {
    return data_.capacity() * sizeof(std::int64_t);
}
