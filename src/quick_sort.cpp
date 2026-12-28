// 快速排序的實作。運作原理見 quick_sort.h。
#include "quick_sort.h"

#include <utility>

namespace {

// 一段等待排序的區間。
struct Range {
    std::size_t first;
    std::size_t last;  // 含尾端
};

// 以自備的堆疊取代函式遞迴，避免輸入退化時遞迴過深而造成堆疊溢位。
// 每次先處理較小的一側、將較大的一側入堆疊，深度不超過 log2(N) <= 64。
// 原因：入堆疊後改處理的那一側，長度不超過原本的一半，因此最多只能減半 64 次。
constexpr std::size_t kMaxDepth = 64;

// 依策略回傳 pivot 的位置。
// First 在已排序的資料上會取到最小值，分割極不平均；
// Middle 與 MedianOfThree 在已排序的資料上會取到中位數，分割最平均。
std::size_t choose_pivot(const std::int64_t* data, Range range, PivotStrategy strategy) {
    const std::size_t middle = range.first + (range.last - range.first) / 2;
    if (strategy == PivotStrategy::First) {
        return range.first;
    }
    if (strategy == PivotStrategy::Middle) {
        return middle;
    }
    const std::int64_t a = data[range.first];
    const std::int64_t b = data[middle];
    const std::int64_t c = data[range.last];
    // 以最多三次比較找出 a、b、c 的中位數，回傳它的位置。
    if (a < b) {
        return b < c ? middle : (a < c ? range.last : range.first);
    }
    return a < c ? range.first : (b < c ? range.last : middle);
}

// Hoare 分割：回傳 j，使 [first, j] <= pivot <= [j + 1, last]，且兩側皆非空。
//   i 由左往右，停在 >= pivot 的元素；j 由右往左，停在 <= pivot 的元素。
//   兩者都站在錯誤的一側，因此交換後各自歸位，再繼續前進，直到 i 與 j 相遇。
//
//     [ 5  2  8  1  9  3 ]  pivot = 5，i 停在 5，j 停在 3，交換
//       i              j
//     [ 3  2  8  1  9  5 ]  i 停在 8，j 停在 1，交換
//             i  j
//     [ 3  2  1  8  9  5 ]  i 與 j 交錯，結束；左側為 3 2 1，右側為 8 9 5
//             j  i
//
//   遇到等於 pivot 的元素也會停下並交換。看似多餘，但能讓大量重複的資料平均分到兩側，
//   不會退化為 O(N^2)。
std::size_t partition(std::int64_t* data, Range range, PivotStrategy strategy) {
    // 將選出的 pivot 換到首位，後面的步驟就不必區分策略。
    std::swap(data[range.first], data[choose_pivot(data, range, strategy)]);
    const std::int64_t pivot = data[range.first];
    std::size_t i = range.first;
    std::size_t j = range.last;
    // pivot 位於首位，第一輪 i 必停在 first，因此 j 不會越過左界。
    while (data[j] > pivot) {
        --j;
    }
    while (i < j) {
        // 交換後，左右兩端各有一個可以擋住 j 與 i 的元素，因此內層迴圈不需要檢查邊界。
        std::swap(data[i], data[j]);
        do {
            ++i;
        } while (data[i] < pivot);
        do {
            --j;
        } while (data[j] > pivot);
    }
    return j;
}

}  // namespace

const char* to_string(PivotStrategy strategy) {
    switch (strategy) {
        case PivotStrategy::First: return "first";
        case PivotStrategy::Middle: return "middle";
        case PivotStrategy::MedianOfThree: return "median3";
    }
    return "unknown";
}

// 以堆疊模擬遞迴。current 為目前要處理的區間，stack 存放尚未處理的區間。
void quick_sort(std::int64_t* data, std::size_t size, PivotStrategy strategy) {
    if (size < 2) {
        return;
    }
    Range stack[kMaxDepth];
    std::size_t depth = 0;
    Range current{0, size - 1};

    while (true) {
        while (current.first < current.last) {
            // 分割後，pivot 不一定在分界上，因此兩側都要繼續排序。
            const std::size_t split = partition(data, current, strategy);
            Range left{current.first, split};
            Range right{split + 1, current.last};
            // 較大的一側留待稍後，先處理較小的一側。
            const bool left_is_smaller = left.last - left.first < right.last - right.first;
            stack[depth++] = left_is_smaller ? right : left;
            current = left_is_smaller ? left : right;
        }
        // 目前的區間已排好；堆疊也空了就代表全部完成。
        if (depth == 0) {
            return;
        }
        current = stack[--depth];
    }
}

std::size_t quick_sort_auxiliary_bytes() {
    return kMaxDepth * sizeof(Range);
}
