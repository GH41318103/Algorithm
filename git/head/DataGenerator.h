#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <random>
#include <string>
#include <vector>

namespace benchmark {

enum class DataDistribution {
    Random,
    NearlySorted,
    HighlyDuplicate
};

inline const char* distributionName(DataDistribution distribution) {
    switch (distribution) {
    case DataDistribution::Random: return "random";
    case DataDistribution::NearlySorted: return "nearly_sorted";
    case DataDistribution::HighlyDuplicate: return "highly_duplicate";
    }
    return "unknown";
}

inline std::vector<int> generateData(
    std::size_t size,
    DataDistribution distribution,
    std::uint32_t seed
) {
    std::mt19937 engine(seed);
    std::vector<int> data(size);

    if (distribution == DataDistribution::Random) {
        std::uniform_int_distribution<int> values(
            std::numeric_limits<int>::min(),
            std::numeric_limits<int>::max()
        );
        for (int& value : data) {
            value = values(engine);
        }
    } else if (distribution == DataDistribution::NearlySorted) {
        for (std::size_t i = 0; i < size; ++i) {
            data[i] = static_cast<int>(i);
        }
        std::uniform_int_distribution<std::size_t> positions(0, size ? size - 1 : 0);
        const std::size_t swapCount = size / 100 + (size > 0 ? 1 : 0);
        for (std::size_t i = 0; i < swapCount; ++i) {
            std::size_t first = positions(engine);
            std::size_t second = positions(engine);
            std::swap(data[first], data[second]);
        }
    } else {
        std::uniform_int_distribution<int> values(0, 100);
        for (int& value : data) {
            value = values(engine);
        }
    }

    return data;
}

} // namespace benchmark
