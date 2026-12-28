// Eytzinger 搜尋的實作。運作原理見 eytzinger_search.h。
#include "eytzinger_search.h"

#include <algorithm>

namespace {

constexpr std::size_t kCacheLine = 64;
constexpr std::size_t kPerLine = kCacheLine / sizeof(std::int64_t);

// 通知 CPU 先將該位址的 cache line 載入快取，不等待結果就繼續執行。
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
// 原因：往左走代表該節點 >= 目標，因此最後一次往左的節點，就是第一個 >= 目標的元素。
// 每往下一層，編號就在尾端加一個位元，往左加 0、往右加 1，所以編號本身記錄了完整路徑。
//   例：在 1 到 7 中找 5，路徑為 1 -> 3 -> 6 -> 12（二進位 1100）。
//       尾端沒有 1，移除一個 0 後得到 110，即位置 6，其值為 5。
// 編號全為 1 代表從未往左，所有元素都比目標小，結果為 0。
inline std::size_t last_left_turn(std::size_t node) {
#if defined(__GNUC__)
    // 反轉位元後，尾端連續 1 的個數就等於尾端連續 0 的個數，可用一個 CPU 指令算出。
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
    // 向後移動到 64 的倍數，讓位置 8k 恰好是 cache line 的開頭；
    // 否則 8k 到 8k+7 會橫跨兩條，一次預取就不夠。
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
// 中序走訪搜尋樹（左子樹、自己、右子樹）會由小到大經過每個節點，
// 因此依此順序放入已排序的資料，得到的就是一棵正確的搜尋樹。
std::size_t EytzingerArray::fill(std::size_t next, std::size_t node) {
    if (node <= size_) {
        next = fill(next, 2 * node);
        tree_[node] = sorted_[next++];
        next = fill(next, 2 * node + 1);
    }
    return next;
}

// 由根節點往下走到超出樹的範圍為止，再由編號反推答案的位置。
bool EytzingerArray::contains(std::int64_t value) const {
    std::size_t node = 1;
    while (node <= size_) {
        // 先載入三層之後的 8 個候選，走到那裡時資料通常已經在快取中。
        prefetch(tree_, node * kPerLine);
        // 比較結果為 1 往右，0 往左，沒有條件跳躍。
        node = 2 * node + static_cast<std::size_t>(tree_[node] < value);
    }
    node = last_left_turn(node);
    return node != 0 && tree_[node] == value;
}
