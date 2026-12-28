// 無分支二分搜尋的實作。運作原理見 branchless_search.h。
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
    // base 為目前範圍的起點，length 為範圍的長度。
    // 第一個 >= value 的元素若存在，始終位於這個範圍內。
    const std::int64_t* base = data_.data();
    std::size_t length = data_.size();
    // 每輪檢查前半段的最後一個元素。若它比 value 小，整個前半段都不可能是答案，起點前進 half；
    // 否則起點不動。兩種情況都將長度減去 half，因此不需要分支。
    while (length > 1) {
        const std::size_t half = length / 2;
        // 用乘法而非條件運算子，確保編譯器不會還原成條件跳躍。
        base += static_cast<std::size_t>(base[half - 1] < value) * half;
        length -= half;
    }
    // 範圍只剩一個元素，確認是否就是目標。
    return *base == value;
}
