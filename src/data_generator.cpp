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

    std::vector<std::int64_t> sorted = dataset.values;
    std::sort(sorted.begin(), sorted.end());
    dataset.linear_queries = make_queries(dataset.values, sorted, linear_query_count, engine);
    dataset.index_queries = make_queries(dataset.values, sorted, index_query_count, engine);
    return dataset;
}
