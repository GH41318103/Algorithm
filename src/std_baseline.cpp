// 標準函式庫對照組的實作。運作原理見 std_baseline.h。
#include "std_baseline.h"

#include <algorithm>
#include <type_traits>

template <typename Container>
StdIndex<Container>::StdIndex(std::size_t capacity, NodeSource source) {
    if (source == NodeSource::Pool) {
        // std::map 的節點另有顏色與三個指標；std::unordered_map 只有一個指標。
        constexpr bool ordered = std::is_same_v<StdIndex, StdMap>;
        state_.slot_size = sizeof(BaselinePair) + (ordered ? 4 : 1) * sizeof(void*);
        pool_ = std::make_unique<MemoryPool>(state_.slot_size, capacity);
        state_.pool = pool_.get();
    }
    clear();
}

// 先銷毀容器再重設記憶體池，順序相反會讓容器歸還已經失效的節點。
template <typename Container>
void StdIndex<Container>::clear() {
    container_.reset();
    if (pool_) {
        pool_->reset();
    }
    container_.emplace(typename Container::allocator_type(&state_));
}

// operator[] 在鍵不存在時會建立次數為 0 的項目，因此可以直接加 1。
template <typename Container>
void StdIndex<Container>::insert(std::int64_t key) {
    ++(*container_)[key];
}

template <typename Container>
bool StdIndex<Container>::erase(std::int64_t key) {
    const auto found = container_->find(key);
    if (found == container_->end()) {
        return false;
    }
    // 次數減為 0 才真正移除節點，與自製結構相同。
    if (--found->second == 0) {
        container_->erase(found);
    }
    return true;
}

template <typename Container>
std::size_t StdIndex<Container>::count(std::int64_t key) const {
    const auto found = container_->find(key);
    return found == container_->end() ? 0 : found->second;
}

template <typename Container>
bool StdIndex<Container>::contains(std::int64_t key) const {
    return container_->find(key) != container_->end();
}

template <typename Container>
std::uint64_t StdIndex<Container>::sum_range(std::int64_t low, std::int64_t high) const {
    std::uint64_t total = 0;
    // std::map 有順序，可由下界開始走到上界；std::unordered_map 沒有順序，必須掃描全部。
    if constexpr (std::is_same_v<StdIndex, StdMap>) {
        for (auto it = container_->lower_bound(low);
             it != container_->end() && it->first <= high; ++it) {
            total += static_cast<std::uint64_t>(it->first) * it->second;
        }
    } else {
        for (const auto& [key, count] : *container_) {
            if (low <= key && key <= high) {
                total += static_cast<std::uint64_t>(key) * count;
            }
        }
    }
    return total;
}

// 與自製結構一樣在獨立的編譯單元實作，兩者都不會被內嵌到測試迴圈。
template class StdIndex<std::map<std::int64_t, std::size_t, std::less<std::int64_t>,
                                 BaselineAllocator<BaselinePair>>>;
template class StdIndex<
    std::unordered_map<std::int64_t, std::size_t, std::hash<std::int64_t>,
                       std::equal_to<std::int64_t>, BaselineAllocator<BaselinePair>>>;

StdSortedArray::StdSortedArray(std::size_t capacity) {
    data_.resize(capacity);  // 預先觸碰分頁
    data_.clear();
}

void StdSortedArray::build(const std::vector<std::int64_t>& values) {
    data_.assign(values.begin(), values.end());
    std::sort(data_.begin(), data_.end());
}

bool StdSortedArray::contains(std::int64_t value) const {
    const auto found = std::lower_bound(data_.begin(), data_.end(), value);
    return found != data_.end() && *found == value;
}
