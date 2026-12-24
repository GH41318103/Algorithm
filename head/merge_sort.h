#pragma once

#include <cstddef>
#include <cstdint>

// 8. 合併排序：非原地、穩定排序。
// buffer 由呼叫端提供，長度至少為 size，藉此將配置成本排除在計時之外。
void merge_sort(std::int64_t* data, std::int64_t* buffer, std::size_t size);
