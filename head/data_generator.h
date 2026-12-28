#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// 產生評測用的輸入資料與查詢鍵。
//
// 三種分布各自檢驗演算法的不同面向：
//   Random           完全隨機的 64 位元整數，代表一般情況
//   NearlySorted     先排序，再交換少數元素；檢驗排序法對既有順序的反應
//   HighlyDuplicate  只有 0 到 100 共 101 種值；檢驗大量重複鍵的處理方式
//
// 以種子初始化亂數產生器，相同的種子必定得到相同的資料，因此結果可以重現；
// 使用多個種子再取平均，則可避免結論只適用於某一組資料。
//
// 高重複資料的出現機率：Uniform 為每種值相同；
// Zipf 為排名第 k 的值與 1/k 成正比，少數值占大多數，較接近真實世界的熱門程度。
enum class Distribution { Random, NearlySorted, HighlyDuplicate };
enum class DuplicateMode { Uniform, Zipf };

const char* to_string(Distribution distribution);

struct GeneratorConfig {
    double perturbation = 0.01;  // 近乎已排序資料中，被挑選進行交換的元素比例
    DuplicateMode duplicate_mode = DuplicateMode::Uniform;
};

// 一次測試所用的輸入。相同 (distribution, size, seed) 必定產生相同內容。
struct Dataset {
    Distribution distribution;
    std::size_t size;
    std::uint64_t seed;
    std::vector<std::int64_t> values;
    std::vector<std::int64_t> linear_queries;  // 供線性結構的 O(N) 搜尋
    std::vector<std::int64_t> index_queries;   // 供搜尋結構
};

// 在記憶體中產生資料與查詢鍵。查詢鍵一半必定存在、一半必定不存在。
Dataset generate_dataset(Distribution distribution, std::size_t size, std::uint64_t seed,
                         std::size_t linear_query_count, std::size_t index_query_count,
                         const GeneratorConfig& config);
