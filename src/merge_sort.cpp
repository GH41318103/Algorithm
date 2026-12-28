// 合併排序的實作。運作原理見 merge_sort.h。
#include "merge_sort.h"

#include <algorithm>

namespace {

// 合併兩段已排序區間 [first, middle) 與 [middle, last)。
// 兩段的開頭就是各自的最小值，因此較小的那個必定是剩餘元素中的最小值。
void merge(std::int64_t* data, std::int64_t* buffer, std::size_t first, std::size_t middle,
           std::size_t last) {
    std::size_t left = first;
    std::size_t right = middle;
    std::size_t out = first;
    // 其中一段取完就結束迴圈。
    while (left < middle && right < last) {
        // 相等時取左側，維持穩定性
        buffer[out++] = data[right] < data[left] ? data[right++] : data[left++];
    }
    // 將尚未取完的那一段接到後面；兩行之中必有一行沒有資料可複製。
    std::copy(data + left, data + middle, buffer + out);
    std::copy(data + right, data + last, buffer + out + (middle - left));
    // 複製回原陣列，供上一層繼續合併。
    std::copy(buffer + first, buffer + last, data + first);
}

// 由上而下的遞迴。每層切半，遞迴深度只有 log2(N)，500 萬筆約 23 層，不會堆疊溢位。
void sort_range(std::int64_t* data, std::int64_t* buffer, std::size_t first, std::size_t last) {
    if (last - first < 2) {
        return;
    }
    const std::size_t middle = first + (last - first) / 2;
    sort_range(data, buffer, first, middle);
    sort_range(data, buffer, middle, last);
    // 此時左右兩半都已排好。
    merge(data, buffer, first, middle, last);
}

}  // namespace

void merge_sort(std::int64_t* data, std::int64_t* buffer, std::size_t size) {
    sort_range(data, buffer, 0, size);
}
