#include "merge_sort.h"

#include <algorithm>

namespace {

// 合併兩段已排序區間 [first, middle) 與 [middle, last)。
void merge(std::int64_t* data, std::int64_t* buffer, std::size_t first, std::size_t middle,
           std::size_t last) {
    std::size_t left = first;
    std::size_t right = middle;
    std::size_t out = first;
    while (left < middle && right < last) {
        // 相等時取左側，維持穩定性
        buffer[out++] = data[right] < data[left] ? data[right++] : data[left++];
    }
    std::copy(data + left, data + middle, buffer + out);
    std::copy(data + right, data + last, buffer + out + (middle - left));
    std::copy(buffer + first, buffer + last, data + first);
}

void sort_range(std::int64_t* data, std::int64_t* buffer, std::size_t first, std::size_t last) {
    if (last - first < 2) {
        return;
    }
    const std::size_t middle = first + (last - first) / 2;
    sort_range(data, buffer, first, middle);
    sort_range(data, buffer, middle, last);
    merge(data, buffer, first, middle, last);
}

}  // namespace

void merge_sort(std::int64_t* data, std::int64_t* buffer, std::size_t size) {
    sort_range(data, buffer, 0, size);
}
