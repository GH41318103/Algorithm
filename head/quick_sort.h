#pragma once

#include <cstddef>
#include <cstdint>

// 7. 快速排序：原地排序，Hoare 分割。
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
