#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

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
