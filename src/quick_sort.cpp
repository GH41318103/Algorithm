#include "quick_sort.h"

#include <utility>

namespace {

struct Range {
    std::size_t first;
    std::size_t last;  // 含尾端
};

// 每次先處理較小的一側、將較大的一側入堆疊，深度不超過 log2(N) <= 64。
constexpr std::size_t kMaxDepth = 64;

std::size_t choose_pivot(const std::int64_t* data, Range range, PivotStrategy strategy) {
    const std::size_t middle = range.first + (range.last - range.first) / 2;
    if (strategy == PivotStrategy::First) {
        return range.first;
    }
    if (strategy == PivotStrategy::Middle) {
        return middle;
    }
    const std::int64_t a = data[range.first];
    const std::int64_t b = data[middle];
    const std::int64_t c = data[range.last];
    if (a < b) {
        return b < c ? middle : (a < c ? range.last : range.first);
    }
    return a < c ? range.first : (b < c ? range.last : middle);
}

// Hoare 分割：回傳 j，使 [first, j] <= pivot <= [j + 1, last]，且兩側皆非空。
std::size_t partition(std::int64_t* data, Range range, PivotStrategy strategy) {
    std::swap(data[range.first], data[choose_pivot(data, range, strategy)]);
    const std::int64_t pivot = data[range.first];
    std::size_t i = range.first;
    std::size_t j = range.last;
    // pivot 位於首位，第一輪 i 必停在 first，因此 j 不會越過左界。
    while (data[j] > pivot) {
        --j;
    }
    while (i < j) {
        std::swap(data[i], data[j]);
        do {
            ++i;
        } while (data[i] < pivot);
        do {
            --j;
        } while (data[j] > pivot);
    }
    return j;
}

}  // namespace

const char* to_string(PivotStrategy strategy) {
    switch (strategy) {
        case PivotStrategy::First: return "first";
        case PivotStrategy::Middle: return "middle";
        case PivotStrategy::MedianOfThree: return "median3";
    }
    return "unknown";
}

void quick_sort(std::int64_t* data, std::size_t size, PivotStrategy strategy) {
    if (size < 2) {
        return;
    }
    Range stack[kMaxDepth];
    std::size_t depth = 0;
    Range current{0, size - 1};

    while (true) {
        while (current.first < current.last) {
            const std::size_t split = partition(data, current, strategy);
            Range left{current.first, split};
            Range right{split + 1, current.last};
            const bool left_is_smaller = left.last - left.first < right.last - right.first;
            stack[depth++] = left_is_smaller ? right : left;
            current = left_is_smaller ? left : right;
        }
        if (depth == 0) {
            return;
        }
        current = stack[--depth];
    }
}

std::size_t quick_sort_auxiliary_bytes() {
    return kMaxDepth * sizeof(Range);
}
