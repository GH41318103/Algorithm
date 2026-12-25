#include "dynamic_workload.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "binary_search.h"
#include "hash_table.h"
#include "platform.h"
#include "red_black_tree.h"
#include "std_baseline.h"
#include "test_runner.h"

namespace {

using Kind = WorkloadOperation::Kind;

constexpr double kLongRunMs = 1000.0;
constexpr double kVeryLongRunMs = 5000.0;
constexpr const char* kHeader = "structure,operation,size,nanoseconds";
const std::vector<std::string> kOperations = {"lookup", "update", "range"};

// 依序執行所有操作，回傳結果摘要。
template <typename Index>
std::uint64_t replay(Index& index, const std::vector<WorkloadOperation>& operations) {
    std::uint64_t digest = 0;
    for (const WorkloadOperation& operation : operations) {
        switch (operation.kind) {
            case Kind::Lookup:
                digest += index.contains(operation.key) ? 1 : 0;
                break;
            case Kind::Insert:
                index.insert(operation.key);
                break;
            case Kind::Erase:
                digest += index.erase(operation.key) ? 1 : 0;
                break;
            case Kind::Range:
                digest += index.sum_range(operation.key, operation.high);
                break;
        }
    }
    return digest;
}

template <typename Index>
void rebuild(Index& index, const std::vector<std::int64_t>& values) {
    index.clear();
    for (std::int64_t value : values) {
        index.insert(value);
    }
}

void rebuild(SortedArray& array, const std::vector<std::int64_t>& values) { array.build(values); }

template <typename Index>
DynamicResult measure(Index index, const DynamicWorkload& workload, std::size_t iterations) {
    std::vector<double> samples;
    std::uint64_t digest = 0;
    for (std::size_t i = 0; i < iterations; ++i) {
        rebuild(*index, workload.initial);
        const std::uint64_t warmup = replay(*index, workload.warmup);
        const double start = now_ms();
        const std::uint64_t timed = replay(*index, workload.operations);
        const double elapsed = now_ms() - start;
        digest = warmup * 31 + timed;
        samples.push_back(elapsed);
        if (elapsed > kVeryLongRunMs || (elapsed > kLongRunMs && samples.size() >= 3)) {
            break;
        }
    }
    return {trimmed_median(samples) * 1e6 / static_cast<double>(workload.operations.size()),
            digest};
}

void check_mix(OperationMix mix) {
    if (!(mix.lookup >= 0.0 && mix.update >= 0.0 && mix.range >= 0.0) ||
        std::abs(mix.lookup + mix.update + mix.range - 1.0) > 1e-9) {
        throw std::invalid_argument("操作比例不可為負，且總和必須為 1");
    }
}

}  // namespace

DynamicWorkload generate_workload(std::size_t size, std::uint64_t seed, OperationMix mix,
                                  std::size_t operation_count) {
    check_mix(mix);
    if (size == 0 || operation_count == 0) {
        throw std::invalid_argument("資料量與操作次數必須大於 0");
    }
    std::mt19937_64 engine(seed);
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    std::uniform_int_distribution<std::int64_t> any(kMin, kMax);
    std::uniform_real_distribution<double> fraction(0.0, 1.0);

    DynamicWorkload workload;
    workload.initial.resize(size);
    for (std::int64_t& value : workload.initial) {
        value = any(engine);
    }

    std::vector<std::int64_t> live = workload.initial;  // 目前存在的鍵，供查詢與刪除挑選
    const auto pick = [&] {
        return std::uniform_int_distribution<std::size_t>(0, live.size() - 1)(engine);
    };
    // 整個值域寬 2^64，乘上 kRangeKeys / N 即平均涵蓋 kRangeKeys 個鍵。
    const double span = std::min(std::ldexp(1.0, 64) * static_cast<double>(kRangeKeys) /
                                     static_cast<double>(size),
                                 std::ldexp(1.0, 62));
    const auto width = static_cast<std::int64_t>(span);
    std::uniform_int_distribution<std::int64_t> range_start(kMin, kMax - width);

    bool insert_next = true;
    const auto update = [&]() -> WorkloadOperation {
        insert_next = !insert_next;
        if (!insert_next) {
            ++workload.insert_count;
            live.push_back(any(engine));
            return {Kind::Insert, live.back(), 0};
        }
        const std::size_t index = pick();
        const std::int64_t key = live[index];
        live[index] = live.back();
        live.pop_back();
        return {Kind::Erase, key, 0};
    };
    const auto lookup = [&]() -> WorkloadOperation {
        return {Kind::Lookup, fraction(engine) < 0.5 ? live[pick()] : any(engine), 0};
    };

    const auto range = [&]() -> WorkloadOperation {
        const std::int64_t low = range_start(engine);
        return {Kind::Range, low, low + width};
    };

    // 各操作的次數精確符合比例，只隨機打散順序；逐次抽籤會讓罕見但昂貴的操作偏離設定。
    const auto fill = [&](std::vector<WorkloadOperation>& output, double update_share,
                          double range_share) {
        const auto count = static_cast<double>(operation_count);
        const auto ranges = static_cast<std::size_t>(std::llround(range_share * count));
        const auto updates = std::min(static_cast<std::size_t>(std::llround(update_share * count)),
                                      operation_count - ranges);
        std::vector<char> order(operation_count, 'L');
        std::fill_n(order.begin(), ranges, 'R');
        std::fill_n(order.begin() + static_cast<std::ptrdiff_t>(ranges), updates, 'U');
        std::shuffle(order.begin(), order.end(), engine);
        for (char kind : order) {
            output.push_back(kind == 'R' ? range() : kind == 'U' ? update() : lookup());
        }
    };
    fill(workload.warmup, mix.range < 1.0 ? mix.update / (1.0 - mix.range) : 0.0, 0.0);
    fill(workload.operations, mix.update, mix.range);
    return workload;
}

const std::vector<std::string>& dynamic_structures() {
    static const std::vector<std::string> names = {"HashTable", "RedBlackTree", "SortedArray",
                                                   "StdUnorderedMap", "StdMap"};
    return names;
}

DynamicResult measure_dynamic(const std::string& structure, const DynamicWorkload& workload,
                              std::size_t iterations) {
    const std::size_t capacity = workload.initial.size() + workload.insert_count;
    if (structure == "HashTable") {
        return measure(std::make_unique<HashTable>(capacity), workload, iterations);
    }
    if (structure == "RedBlackTree") {
        return measure(std::make_unique<RedBlackTree>(capacity), workload, iterations);
    }
    if (structure == "SortedArray") {
        return measure(std::make_unique<SortedArray>(capacity), workload, iterations);
    }
    if (structure == "StdUnorderedMap") {
        return measure(std::make_unique<StdUnorderedMap>(capacity, NodeSource::Heap), workload,
                       iterations);
    }
    if (structure == "StdMap") {
        return measure(std::make_unique<StdMap>(capacity, NodeSource::Heap), workload,
                       iterations);
    }
    throw std::invalid_argument("不支援動態操作的結構：" + structure);
}

const std::vector<std::string>& DynamicCostModel::candidates() {
    static const std::vector<std::string> names = {"HashTable", "RedBlackTree", "SortedArray"};
    return names;
}

DynamicCostModel::DynamicCostModel(std::vector<DynamicCostPoint> points)
    : points_(std::move(points)) {
    std::map<std::pair<std::string, std::string>, std::vector<std::size_t>> sizes;
    for (const DynamicCostPoint& p : points_) {
        if (!(p.nanoseconds > 0.0) || p.size == 0) {
            throw std::invalid_argument("動態校準資料的數值無效：" + p.structure);
        }
        sizes[{p.structure, p.operation}].push_back(p.size);
    }
    std::vector<std::size_t> expected;
    for (const std::string& structure : candidates()) {
        for (const std::string& operation : kOperations) {
            std::vector<std::size_t>& found = sizes[{structure, operation}];
            std::sort(found.begin(), found.end());
            if (expected.empty()) {
                expected = found;
            }
            if (found.size() < 2 || found != expected ||
                std::adjacent_find(found.begin(), found.end()) != found.end()) {
                throw std::invalid_argument("動態校準資料不完整或重複：" + structure + "/" +
                                            operation);
            }
        }
    }
    std::sort(points_.begin(), points_.end(),
              [](const DynamicCostPoint& a, const DynamicCostPoint& b) { return a.size < b.size; });
}

DynamicCostModel DynamicCostModel::load(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("無法讀取校準檔 " + path.string() +
                                 "，請先執行 dynamic_benchmark calibrate");
    }
    std::string line;
    std::getline(file, line);
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    if (line != kHeader) {
        throw std::invalid_argument("校準檔的欄位不符：" + path.string());
    }
    std::vector<DynamicCostPoint> points;
    while (std::getline(file, line)) {
        if (line.empty() || line == "\r") {
            continue;
        }
        std::replace(line.begin(), line.end(), ',', ' ');
        std::istringstream fields(line);
        DynamicCostPoint p;
        if (!(fields >> p.structure >> p.operation >> p.size >> p.nanoseconds)) {
            throw std::invalid_argument("校準檔格式錯誤：" + line);
        }
        points.push_back(p);
    }
    return DynamicCostModel(std::move(points));
}

void DynamicCostModel::save(const std::filesystem::path& path) const {
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
    std::ofstream file(path);
    file << kHeader << '\n' << std::setprecision(9);
    for (const DynamicCostPoint& p : points_) {
        file << p.structure << ',' << p.operation << ',' << p.size << ',' << p.nanoseconds << '\n';
    }
    file.close();
    if (!file) {
        throw std::runtime_error("無法寫入 " + path.string());
    }
}

double DynamicCostModel::estimate(const std::string& structure, std::size_t size,
                                  OperationMix mix) const {
    check_mix(mix);
    const auto cost = [&](const std::string& operation) {
        std::vector<const DynamicCostPoint*> row;  // 建構時已依資料量排序
        for (const DynamicCostPoint& p : points_) {
            if (p.structure == structure && p.operation == operation) {
                row.push_back(&p);
            }
        }
        if (row.size() < 2) {
            throw std::invalid_argument("沒有校準資料：" + structure + "/" + operation);
        }
        std::size_t upper = 1;
        while (upper + 1 < row.size() && row[upper]->size < size) {
            ++upper;
        }
        const DynamicCostPoint& a = *row[upper - 1];
        const DynamicCostPoint& b = *row[upper];
        const double x0 = std::log(static_cast<double>(a.size));
        const double x1 = std::log(static_cast<double>(b.size));
        const double t =
            (std::log(static_cast<double>(std::max<std::size_t>(size, 1))) - x0) / (x1 - x0);
        return std::exp((1.0 - t) * std::log(a.nanoseconds) + t * std::log(b.nanoseconds));
    };
    return mix.lookup * cost("lookup") + mix.update * cost("update") + mix.range * cost("range");
}

std::string DynamicCostModel::choose(std::size_t size, OperationMix mix) const {
    std::string best;
    double best_cost = 0.0;
    for (const std::string& structure : candidates()) {
        const double cost = estimate(structure, size, mix);
        if (best.empty() || cost < best_cost) {
            best = structure;
            best_cost = cost;
        }
    }
    return best;
}
