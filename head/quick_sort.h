#pragma once

#include <cstddef>
#include <cstdint>

// 7. 快速排序：原地排序，Hoare 分割。
//
// 運作原理（分治法：先分割，再各自排序）
//   1. 選一個元素作為基準（pivot）。
//   2. 分割：把 <= pivot 的元素移到左側，>= pivot 的移到右側。
//   3. 對左右兩側重複同樣的步驟，直到每段只剩一個元素。
//
//     [ 5  2  8  1  9  3 ]   pivot = 5
//     [ 3  2  1 | 8  9  5 ]  左側都 <= 5，右側都 >= 5
//     [ 1  2  3 | 5  8  9 ]  兩側各自排序後，整體就已排好，不需要合併
//
// 複雜度：平均 O(N log N)；每次都切得極不平均時最差 O(N^2)。
//   以首元素為 pivot，遇到已排序的輸入，每次只能分出一個元素，正是最差情況。
// 空間：原地排序，只需要固定大小的堆疊（1 KB）。
// 性質：不穩定，相等的元素可能改變先後順序。
enum class PivotStrategy {
    First,          // 取首元素：教科書版本，已排序輸入會退化
    Middle,         // 取中間元素
    MedianOfThree   // 取首、中、尾的中位數
};

const char* to_string(PivotStrategy strategy);

void quick_sort(std::int64_t* data, std::size_t size,
                PivotStrategy strategy = PivotStrategy::First);

// 輔助空間：固定大小的區間堆疊，與輸入是否退化無關。
std::size_t quick_sort_auxiliary_bytes();
