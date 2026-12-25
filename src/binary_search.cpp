#include "binary_search.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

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

void SortedArray::insert(std::int64_t value) {
    const std::size_t index = binary_search_lower_bound(data_.data(), data_.size(), value);
    data_.insert(data_.begin() + static_cast<std::ptrdiff_t>(index), value);
}

bool SortedArray::erase(std::int64_t value) {
    const std::size_t index = binary_search_lower_bound(data_.data(), data_.size(), value);
    if (index == data_.size() || data_[index] != value) {
        return false;
    }
    // 每次搬移 4 KB。Windows 執行階段的 memmove 將大區塊往前搬一格時會慢 10 倍以上，
    // 若直接使用 vector::erase，量到的會是這個缺陷而不是資料結構本身。
    constexpr std::size_t kChunk = 512;
    const std::size_t last = data_.size() - 1;
    for (std::size_t i = index; i < last; i += kChunk) {
        const std::size_t count = std::min(kChunk, last - i);
        std::memmove(&data_[i], &data_[i + 1], count * sizeof(std::int64_t));
    }
    data_.pop_back();
    return true;
}

std::uint64_t SortedArray::sum_range(std::int64_t low, std::int64_t high) const {
    std::uint64_t total = 0;
    for (std::size_t i = binary_search_lower_bound(data_.data(), data_.size(), low);
         i < data_.size() && data_[i] <= high; ++i) {
        total += static_cast<std::uint64_t>(data_[i]);
    }
    return total;
}

std::size_t SortedArray::memory_bytes() const {
    return data_.capacity() * sizeof(std::int64_t);
}
