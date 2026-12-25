#include "branchless_search.h"

#include <algorithm>

BranchlessArray::BranchlessArray(std::size_t capacity) {
    data_.resize(capacity);  // 預先觸碰分頁
    data_.clear();
}

void BranchlessArray::build(const std::vector<std::int64_t>& values) {
    data_.assign(values.begin(), values.end());
    std::sort(data_.begin(), data_.end());
}

bool BranchlessArray::contains(std::int64_t value) const {
    if (data_.empty()) {
        return false;
    }
    const std::int64_t* base = data_.data();
    std::size_t length = data_.size();
    while (length > 1) {
        const std::size_t half = length / 2;
        // 用乘法而非條件運算子，確保編譯器不會還原成條件跳躍。
        base += static_cast<std::size_t>(base[half - 1] < value) * half;
        length -= half;
    }
    return *base == value;
}
