#include "eytzinger_search.h"

#include <algorithm>

namespace {

constexpr std::size_t kCacheLine = 64;
constexpr std::size_t kPerLine = kCacheLine / sizeof(std::int64_t);

inline void prefetch(const std::int64_t* tree, std::size_t index) {
#if defined(__GNUC__)
    // 位址可能超出陣列；預取不會觸發錯誤，因此以整數計算位址即可。
    __builtin_prefetch(reinterpret_cast<const void*>(reinterpret_cast<std::uintptr_t>(tree) +
                                                     index * sizeof(std::int64_t)));
#else
    (void)tree;
    (void)index;
#endif
}

// 移除尾端連續的 1 以及其後的一個 0，回到最後一次往左走的節點。
inline std::size_t last_left_turn(std::size_t node) {
#if defined(__GNUC__)
    return node >> (__builtin_ctzll(~static_cast<unsigned long long>(node)) + 1);
#else
    while (node & 1) {
        node >>= 1;
    }
    return node >> 1;
#endif
}

}  // namespace

EytzingerArray::EytzingerArray(std::size_t capacity)
    : sorted_(capacity), storage_(capacity + 1 + kPerLine) {
    const auto address = reinterpret_cast<std::uintptr_t>(storage_.data());
    const std::size_t offset = (kCacheLine - address % kCacheLine) % kCacheLine;
    tree_ = storage_.data() + offset / sizeof(std::int64_t);
}

void EytzingerArray::build(const std::vector<std::int64_t>& values) {
    std::copy(values.begin(), values.end(), sorted_.begin());
    size_ = values.size();
    std::sort(sorted_.begin(), sorted_.begin() + static_cast<std::ptrdiff_t>(size_));
    fill(0, 1);
}

// 以中序走訪填入已排序的資料，回傳下一個要填入的位置。
std::size_t EytzingerArray::fill(std::size_t next, std::size_t node) {
    if (node <= size_) {
        next = fill(next, 2 * node);
        tree_[node] = sorted_[next++];
        next = fill(next, 2 * node + 1);
    }
    return next;
}

bool EytzingerArray::contains(std::int64_t value) const {
    std::size_t node = 1;
    while (node <= size_) {
        prefetch(tree_, node * kPerLine);
        node = 2 * node + static_cast<std::size_t>(tree_[node] < value);
    }
    node = last_left_turn(node);
    return node != 0 && tree_[node] == value;
}
