// 資料產生器的實作。三種分布的用途見 data_generator.h。
#include "data_generator.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <utility>

namespace {

using Engine = std::mt19937_64;

constexpr std::int64_t kDuplicateMax = 100;  // 高重複資料的數值範圍為 [0, 100]
constexpr double kZipfExponent = 1.0;

// 在 64 位元整數的完整範圍內均勻取值，實務上不會出現重複。
std::int64_t random_int64(Engine& engine) {
    std::uniform_int_distribution<std::int64_t> any(std::numeric_limits<std::int64_t>::min(),
                                                    std::numeric_limits<std::int64_t>::max());
    return any(engine);
}

std::vector<std::int64_t> make_random(std::size_t size, Engine& engine) {
    std::vector<std::int64_t> values(size);
    for (std::int64_t& value : values) {
        value = random_int64(engine);
    }
    return values;
}

// 先產生隨機資料並排序，再隨機挑選位置交換，破壞少量順序。
std::vector<std::int64_t> make_nearly_sorted(std::size_t size, double perturbation,
                                             Engine& engine) {
    std::vector<std::int64_t> values = make_random(size, engine);
    std::sort(values.begin(), values.end());

    // 每次交換會移動兩個元素，因此交換次數為比例的一半。
    const auto swaps =
        static_cast<std::size_t>(std::llround(static_cast<double>(size) * perturbation / 2.0));
    std::uniform_int_distribution<std::size_t> position(0, size - 1);
    for (std::size_t i = 0; i < swaps; ++i) {
        const std::size_t a = position(engine);
        const std::size_t b = position(engine);
        std::swap(values[a], values[b]);
    }
    return values;
}

std::vector<std::int64_t> make_duplicates(std::size_t size, DuplicateMode mode, Engine& engine) {
    std::vector<std::int64_t> values(size);
    if (mode == DuplicateMode::Uniform) {
        std::uniform_int_distribution<std::int64_t> small(0, kDuplicateMax);
        for (std::int64_t& value : values) {
            value = small(engine);
        }
        return values;
    }

    // Zipf 分布：排名第 k 的值權重為 1/k，再由 discrete_distribution 依權重抽樣。
    std::vector<double> weights;
    for (std::int64_t rank = 1; rank <= kDuplicateMax + 1; ++rank) {
        weights.push_back(1.0 / std::pow(static_cast<double>(rank), kZipfExponent));
    }
    std::discrete_distribution<std::int64_t> zipf(weights.begin(), weights.end());
    for (std::int64_t& value : values) {
        value = zipf(engine);
    }
    return values;
}

// 產生查詢鍵：一半取自現有資料（必定命中），一半為資料中沒有的值（必定落空）。
// 兩者的成本不同，例如線性搜尋落空時必須看完全部資料，因此固定比例才能公平比較。
std::vector<std::int64_t> make_queries(const std::vector<std::int64_t>& values,
                                       const std::vector<std::int64_t>& sorted, std::size_t count,
                                       Engine& engine) {
    std::vector<std::int64_t> queries;
    queries.reserve(count);
    std::uniform_int_distribution<std::size_t> position(0, values.size() - 1);
    while (queries.size() < count) {
        if (queries.size() % 2 == 0) {
            queries.push_back(values[position(engine)]);
            continue;
        }
        // 隨機取值後以二分搜尋確認不存在，存在就重新抽取。
        std::int64_t missing = random_int64(engine);
        while (std::binary_search(sorted.begin(), sorted.end(), missing)) {
            missing = random_int64(engine);
        }
        queries.push_back(missing);
    }
    // 打散命中與未命中，避免固定交錯的規律被分支預測器學會。
    std::shuffle(queries.begin(), queries.end(), engine);
    return queries;
}

}  // namespace

const char* to_string(Distribution distribution) {
    switch (distribution) {
        case Distribution::Random: return "random";
        case Distribution::NearlySorted: return "nearly_sorted";
        case Distribution::HighlyDuplicate: return "highly_duplicate";
    }
    return "unknown";
}

// 資料、線性查詢與索引查詢依序取自同一個亂數產生器，因此由種子完全決定。
Dataset generate_dataset(Distribution distribution, std::size_t size, std::uint64_t seed,
                         std::size_t linear_query_count, std::size_t index_query_count,
                         const GeneratorConfig& config) {
    Engine engine(seed);
    Dataset dataset{distribution, size, seed, {}, {}, {}};
    if (size == 0) {
        return dataset;
    }

    switch (distribution) {
        case Distribution::Random:
            dataset.values = make_random(size, engine);
            break;
        case Distribution::NearlySorted:
            dataset.values = make_nearly_sorted(size, config.perturbation, engine);
            break;
        case Distribution::HighlyDuplicate:
            dataset.values = make_duplicates(size, config.duplicate_mode, engine);
            break;
    }

    // 排序後的副本只用來確認查詢鍵是否存在，不會交給受測的演算法。
    std::vector<std::int64_t> sorted = dataset.values;
    std::sort(sorted.begin(), sorted.end());
    dataset.linear_queries = make_queries(dataset.values, sorted, linear_query_count, engine);
    dataset.index_queries = make_queries(dataset.values, sorted, index_query_count, engine);
    return dataset;
}
