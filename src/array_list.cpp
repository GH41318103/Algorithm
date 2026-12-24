#include "array_list.h"

ArrayList::ArrayList(std::size_t capacity) {
    // 與節點結構的記憶體池條件一致：先配置並觸碰分頁，計時區段內不再擴容。
    data_.resize(capacity);
    data_.clear();
}

std::uint64_t ArrayList::sum() const {
    std::uint64_t total = 0;  // 無號數溢位為定義良好的行為
    for (std::int64_t value : data_) {
        total += static_cast<std::uint64_t>(value);
    }
    return total;
}

bool ArrayList::contains(std::int64_t value) const {
    for (std::int64_t item : data_) {
        if (item == value) {
            return true;
        }
    }
    return false;
}

std::size_t ArrayList::memory_bytes() const {
    return data_.capacity() * sizeof(std::int64_t);
}
