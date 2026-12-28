// 陣列的實作。運作原理見 array_list.h。
#include "array_list.h"

ArrayList::ArrayList(std::size_t capacity) {
    // 與節點結構的記憶體池條件一致：先配置並觸碰分頁，計時區段內不再擴容。
    data_.resize(capacity);
    data_.clear();
}

// 走訪：由前往後讀取每個元素一次並累加，O(N)。
// 加總的目的是讓編譯器無法省略走訪，同時提供可以比對的結果。
std::uint64_t ArrayList::sum() const {
    std::uint64_t total = 0;  // 無號數溢位為定義良好的行為
    for (std::int64_t value : data_) {
        total += static_cast<std::uint64_t>(value);
    }
    return total;
}

// 線性搜尋：資料沒有排序，只能逐一比較。找到就提早結束，平均檢查 N/2 個；
// 目標不存在時必須看完全部 N 個。
bool ArrayList::contains(std::int64_t value) const {
    for (std::int64_t item : data_) {
        if (item == value) {
            return true;
        }
    }
    return false;
}

// 以實際配置的容量計算，而不是目前的元素個數。
std::size_t ArrayList::memory_bytes() const {
    return data_.capacity() * sizeof(std::int64_t);
}
