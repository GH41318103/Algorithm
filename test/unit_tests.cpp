// 以標準函式庫為對照，驗證 8 種演算法與測試框架。不依賴外部測試套件。
//
// 運作原理
//   對相同的輸入，分別以自製實作與標準函式庫（std::sort、std::map 等）計算，結果必須相同。
//   標準函式庫經過長期驗證，因此可作為標準答案。
//   輸入涵蓋空的資料、單一元素、極大與極小值、全部相同、升序與降序等容易出錯的情況。
//
//   CHECK 失敗時印出檔名、行號與條件，但會繼續執行，因此一次就能看到所有問題。
//   任何一項失敗時，程式回傳非 0，ctest 就會判定為失敗。
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <new>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "algorithm_selector.h"
#include "array_list.h"
#include "binary_search.h"
#include "branchless_search.h"
#include "data_generator.h"
#include "dynamic_workload.h"
#include "eytzinger_search.h"
#include "hash_table.h"
#include "linked_list.h"
#include "memory_pool.h"
#include "merge_sort.h"
#include "options.h"
#include "platform.h"
#include "quick_sort.h"
#include "red_black_tree.h"
#include "std_baseline.h"
#include "test_runner.h"
#include "unrolled_linked_list.h"

namespace {

// 失敗的檢查項目總數。
int failures = 0;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            ++failures;                                                           \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #condition \
                      << std::endl;                                               \
        }                                                                         \
    } while (false)

using Values = std::vector<std::int64_t>;

const std::vector<Distribution> kDistributions = {
    Distribution::Random, Distribution::NearlySorted, Distribution::HighlyDuplicate};

// 邊界案例加上三種分布的各種大小
std::vector<Values> make_inputs() {
    constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    std::vector<Values> inputs = {
        {}, {7}, {2, 1}, {1, 2}, {5, 5}, {kMax, kMin, 0, kMin, kMax, -1}, Values(1000, 3)};
    Values ascending, descending;
    for (std::int64_t i = 0; i < 2000; ++i) {
        ascending.push_back(i);
        descending.push_back(-i);
    }
    inputs.push_back(ascending);
    inputs.push_back(descending);
    for (std::size_t size = 3; size <= 40; ++size) {
        inputs.push_back(
            generate_dataset(Distribution::HighlyDuplicate, size, size, 0, 0, {}).values);
        inputs.push_back(generate_dataset(Distribution::Random, size, size, 0, 0, {}).values);
    }
    for (Distribution distribution : kDistributions) {
        inputs.push_back(generate_dataset(distribution, 20000, 42, 0, 0, {}).values);
    }
    return inputs;
}

// 動作是否因參數不合法而被拒絕。
bool rejected(const std::function<void()>& action) {
    try {
        action();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

// 檢查線性結構的大小、總和與搜尋結果，三種結構共用。
template <typename List>
void check_list(List& list, const Values& input) {
    // 執行兩輪以確認 clear() 後可重複使用
    for (int round = 0; round < 2; ++round) {
        list.clear();
        CHECK(list.size() == 0);
        CHECK(list.sum() == 0);
        CHECK(!list.contains(1));
        std::uint64_t expected = 0;
        for (std::int64_t value : input) {
            list.push_back(value);
            expected += static_cast<std::uint64_t>(value);
        }
        CHECK(list.size() == input.size());
        CHECK(list.sum() == expected);
        if (!input.empty()) {
            CHECK(list.contains(input.front()));
            CHECK(list.contains(input[input.size() / 2]));
            CHECK(list.contains(input.back()));
        }
        // 一個幾乎必定不存在的值，用來檢查搜尋落空的情況。
        const std::int64_t absent = 123456789;
        CHECK(list.contains(absent) ==
              (std::find(input.begin(), input.end(), absent) != input.end()));
    }
}

// 檢查雜湊表與樹狀結構：每個鍵的出現次數必須與 std::map 統計的相同。
template <typename Index>
void check_index(Index& index, const Values& input) {
    for (int round = 0; round < 2; ++round) {
        index.clear();
        CHECK(!index.contains(1));
        std::map<std::int64_t, std::size_t> expected;
        for (std::int64_t value : input) {
            index.insert(value);
            ++expected[value];
        }
        CHECK(index.unique_size() == expected.size());
        bool all_match = true;
        for (const auto& entry : expected) {
            all_match = all_match && index.count(entry.first) == entry.second;
            const std::int64_t neighbour = entry.first ^ 1;  // 相鄰鍵通常不存在
            all_match =
                all_match && index.contains(neighbour) == (expected.count(neighbour) != 0);
        }
        CHECK(all_match);
    }
}

// 三種線性結構 x 兩種節點配置 x 所有輸入。
void test_linear_structures() {
    for (const Values& input : make_inputs()) {
        ArrayList array(input.size());
        check_list(array, input);
        for (NodeLayout layout : {NodeLayout::Sequential, NodeLayout::Scattered}) {
            LinkedList linked(input.size(), layout);
            check_list(linked, input);
            UnrolledLinkedList unrolled(input.size(), layout);
            check_list(unrolled, input);
        }
    }
}

// 檢查查詢用的陣列：每個現有的鍵、它的相鄰鍵，以及整數的最小與最大值。
template <typename Array>
void check_search_array(const Values& input) {
    Array array(input.size());
    for (int round = 0; round < 2; ++round) {
        array.build(input);
        CHECK(array.size() == input.size());
        Values sorted = input;
        std::sort(sorted.begin(), sorted.end());
        bool all_match = true;
        for (std::int64_t value : input) {
            for (std::int64_t key : {value, value ^ 1}) {
                all_match = all_match && array.contains(key) ==
                                             std::binary_search(sorted.begin(), sorted.end(), key);
            }
        }
        for (std::int64_t key : {std::numeric_limits<std::int64_t>::min(), std::int64_t{0},
                                 std::numeric_limits<std::int64_t>::max()}) {
            all_match = all_match && array.contains(key) ==
                                         std::binary_search(sorted.begin(), sorted.end(), key);
        }
        CHECK(all_match);
    }
}

// 所有搜尋結構，包含改良版與標準函式庫對照組。
void test_search_structures() {
    // 每一種長度都測，涵蓋 Eytzinger 樹最底層未填滿的所有情況。
    for (std::int64_t size = 0; size <= 130; ++size) {
        Values input;
        for (std::int64_t i = 0; i < size; ++i) {
            input.push_back((i * 37 % size) * 2);
        }
        check_search_array<SortedArray>(input);
        check_search_array<BranchlessArray>(input);
        check_search_array<EytzingerArray>(input);
        check_search_array<StdSortedArray>(input);
    }
    for (const Values& input : make_inputs()) {
        check_search_array<BranchlessArray>(input);
        check_search_array<EytzingerArray>(input);
        check_search_array<StdSortedArray>(input);
        for (NodeSource source : {NodeSource::Heap, NodeSource::Pool}) {
            StdMap map(input.size(), source);
            check_index(map, input);
            StdUnorderedMap unordered(input.size(), source);
            check_index(unordered, input);
        }
    }
    for (const Values& input : make_inputs()) {
        for (NodeLayout layout : {NodeLayout::Sequential, NodeLayout::Scattered}) {
            HashTable table(input.size(), layout);
            check_index(table, input);
            CHECK(table.unique_size() <= table.bucket_count());
            RedBlackTree tree(input.size(), layout);
            check_index(tree, input);
            CHECK(tree.is_valid());
        }

        SortedArray array(input.size());
        array.build(input);
        const std::multimap<std::int64_t, int> expected = [&] {
            std::multimap<std::int64_t, int> map;
            for (std::int64_t v : input) map.emplace(v, 0);
            return map;
        }();
        bool all_match = true;
        for (std::int64_t v : input) {
            all_match = all_match && array.contains(v) &&
                        array.contains(v ^ 1) == (expected.count(v ^ 1) != 0);
        }
        CHECK(all_match);
        CHECK(array.contains(987654321) == (expected.count(987654321) != 0));
    }

    // 重複的鍵應回傳第一個的位置；比所有元素都大時回傳資料長度。
    const Values sorted = {1, 3, 3, 5};
    CHECK(binary_search_lower_bound(sorted.data(), sorted.size(), 0) == 0);
    CHECK(binary_search_lower_bound(sorted.data(), sorted.size(), 3) == 1);
    CHECK(binary_search_lower_bound(sorted.data(), sorted.size(), 4) == 3);
    CHECK(binary_search_lower_bound(sorted.data(), sorted.size(), 6) == 4);
}

// 三種 pivot 策略的快速排序與合併排序，輸出必須與 std::sort 完全相同。
void test_sorting() {
    for (const Values& input : make_inputs()) {
        Values expected = input;
        std::sort(expected.begin(), expected.end());
        for (PivotStrategy pivot :
             {PivotStrategy::First, PivotStrategy::Middle, PivotStrategy::MedianOfThree}) {
            Values data = input;
            quick_sort(data.data(), data.size(), pivot);
            CHECK(data == expected);
        }
        Values data = input;
        Values buffer(input.size());
        merge_sort(data.data(), buffer.data(), data.size());
        CHECK(data == expected);
    }
}

// 每個槽位只能交出一次、起點對齊 64 bytes、用盡時丟出例外、重設後可再使用。
void test_memory_pool() {
    for (NodeLayout layout : {NodeLayout::Sequential, NodeLayout::Scattered}) {
        MemoryPool pool(64, 100, layout);
        std::vector<void*> slots;
        for (int i = 0; i < 100; ++i) {
            slots.push_back(pool.allocate());
        }
        std::sort(slots.begin(), slots.end());
        CHECK(std::unique(slots.begin(), slots.end()) == slots.end());
        CHECK(reinterpret_cast<std::uintptr_t>(slots.front()) % MemoryPool::kAlignment == 0);
        bool exhausted = false;
        try {
            pool.allocate();
        } catch (const std::bad_alloc&) {
            exhausted = true;
        }
        CHECK(exhausted);
        pool.reset();
        CHECK(pool.used_bytes() == 0);
        CHECK(pool.allocate() != nullptr);
    }
}

// 相同種子得到相同資料、不同種子得到不同資料、命中恰為一半，且分布符合設定。
void test_data_generator() {
    constexpr std::size_t kSize = 50000;
    for (Distribution distribution : kDistributions) {
        const Dataset a = generate_dataset(distribution, kSize, 42, 32, 1000, {});
        const Dataset b = generate_dataset(distribution, kSize, 42, 32, 1000, {});
        const Dataset c = generate_dataset(distribution, kSize, 100, 32, 1000, {});
        CHECK(a.values.size() == kSize);
        CHECK(a.values == b.values);
        CHECK(a.index_queries == b.index_queries);
        CHECK(a.values != c.values);

        Values sorted = a.values;
        std::sort(sorted.begin(), sorted.end());
        const auto hits =
            std::count_if(a.index_queries.begin(), a.index_queries.end(), [&](std::int64_t q) {
                return std::binary_search(sorted.begin(), sorted.end(), q);
            });
        CHECK(hits == 500);

        if (distribution == Distribution::NearlySorted) {
            std::size_t moved = 0;
            for (std::size_t i = 0; i < kSize; ++i) {
                moved += a.values[i] != sorted[i];
            }
            CHECK(moved > kSize * 8 / 1000 && moved <= kSize / 100);  // 約 1%
        }
        if (distribution == Distribution::HighlyDuplicate) {
            CHECK(sorted.front() == 0 && sorted.back() == 100);
        }
    }

    // Zipf 分布中，排名第 1 的值應遠多於排名第 11 的值（理論上為 11 倍）。
    GeneratorConfig zipf;
    zipf.duplicate_mode = DuplicateMode::Zipf;
    const Values values =
        generate_dataset(Distribution::HighlyDuplicate, kSize, 42, 0, 0, zipf).values;
    CHECK(std::count(values.begin(), values.end(), 0) >
          5 * std::count(values.begin(), values.end(), 10));
}

// 統計函式以手算的結果驗證，並以小資料量實際執行一次完整流程。
void test_runner_and_statistics() {
    CHECK(trimmed_median({5.0}) == 5.0);
    CHECK(trimmed_median({1.0, 3.0}) == 2.0);
    CHECK(trimmed_median({100.0, 2.0, 1.0, 3.0}) == 2.5);

    RunnerConfig config;
    config.sizes = {1, 500};
    config.seeds = {42, 100};
    config.distributions = kDistributions;
    config.iterations = 3;
    config.warmup = 1;
    config.index_queries = 100;
    const auto records = TestRunner(config).run();
    // 每個種子：線性 3 種 x 3 操作 + 搜尋 3 種 x 2 操作 + 排序 2 種 = 17 筆
    CHECK(records.size() == 2 * 2 * 3 * 17);
    const auto summaries = summarize(records);
    CHECK(summaries.size() == 2 * 3 * 17);
    CHECK(std::all_of(summaries.begin(), summaries.end(), [](const SummaryRecord& s) {
        return s.seed_count == 2 && s.min_ms <= s.average_ms && s.average_ms <= s.max_ms &&
               s.average_memory_bytes > 0;
    }));

    CHECK(!records[0].energy && summaries[0].energy_count == 0);

    // 20 J / 2 s = 10 W，扣除閒置 4 W；操作佔 1 s、共 10 次，每次 0.1 s
    const EnergyResult energy = energy_per_operation(20.0, 2.0, 1.0, 10, 4.0);
    CHECK(std::abs(energy.package_joules - 1.0) < 1e-12);
    CHECK(std::abs(energy.net_joules - 0.6) < 1e-12);

    // 兩個種子的彙整：平均、最小與最大值。
    std::vector<BenchmarkRecord> pair = {records[0], records[0]};
    pair[0].median_ms = 1.0;
    pair[1].median_ms = 3.0;
    CHECK(summarize(pair).size() == 1 && summarize(pair)[0].average_ms == 2.0);

    pair[0].energy = EnergyResult{-1.0, 2.0, 5.0};
    pair[1].energy = EnergyResult{3.0, 6.0, 5.0};
    const SummaryRecord s = summarize(pair)[0];
    CHECK(s.average_net_joules == 1.0 && s.min_net_joules == -1.0 && s.max_net_joules == 3.0);
    CHECK(s.average_package_joules == 4.0 && s.min_package_joules == 2.0 &&
          s.max_package_joules == 6.0);
}

// 正確的參數應寫入設定；不合理的參數一律要被拒絕。
void test_options() {
    const auto parse = [](std::vector<const char*> args) {
        args.insert(args.begin(), "benchmark");
        return parse_options(static_cast<int>(args.size()), args.data());
    };
    CHECK(parse({}).runner.sizes.size() == 9);
    CHECK(parse({}).runner.seeds.size() == 5);
    CHECK((parse({"--sizes", "10,20,10"}).runner.sizes == std::vector<std::size_t>{10, 20}));
    CHECK(parse({"--pivot", "median3"}).runner.cases.pivot == PivotStrategy::MedianOfThree);
    CHECK(parse({"--help"}).show_help);
    CHECK(parse({}).core == CoreType::Performance);
    CHECK(parse({"--core", "efficiency"}).core == CoreType::Efficiency);
    CHECK(!parse({}).runner.measure_energy);
    CHECK(parse({"--energy", "--sizes", "10"}).runner.measure_energy);
    CHECK(parse({"--energy-seconds", "5"}).runner.measure_energy);
    CHECK(parse({"--energy-seconds", "5"}).runner.energy_seconds == 5);

    const std::vector<std::vector<const char*>> invalid = {
        {"--sizes", "0"},     {"--sizes", "-5"},      {"--sizes", "abc"}, {"--sizes"},
        {"--algo", "Foo"},    {"--core", "fast"},    {"--perturb", "2"},     {"--bogus", "1"},   {"--iterations", "0"},
        {"--energy-seconds", "0"}, {"--sizes", ","},     {"--perturb", "0.1x"}};
    for (const auto& args : invalid) {
        bool rejected = false;
        try {
            parse(args);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        CHECK(rejected);
    }
}

// 人造成本：快速排序在錯位少時很慢；雜湊表建立貴、查詢便宜；紅黑樹兩者皆貴。
std::vector<CalibrationPoint> make_calibration(double hash_watts) {
    std::vector<CalibrationPoint> points;
    for (bool few : {false, true}) {
        for (double disorder : few ? std::vector<double>{1.0} : std::vector<double>{0.01, 1.0}) {
            for (std::size_t size : {1000, 100000}) {
                const double n = static_cast<double>(size) / 1000.0;
                const auto add = [&](const char* s, const char* o, double ms, double watts) {
                    points.push_back({s, o, few, disorder, size, ms, watts});
                };
                add("QuickSort", "sort", n * (disorder < 0.5 ? 4.0 : 1.0), 20.0);
                add("MergeSort", "sort", n * 2.0, 20.0);
                add("HashTable", "build", n * 10.0, hash_watts);
                add("HashTable", "search", 0.01, hash_watts);
                add("RedBlackTree", "build", n * 20.0, 20.0);
                add("RedBlackTree", "search", 0.5, 20.0);
                add("BinarySearch", "build", n * 1.0, 20.0);
                add("BinarySearch", "search", 0.1, 20.0);
            }
        }
    }
    return points;
}

// 自動選擇：特徵估計、成本內插、選擇結果、校準檔讀寫與錯誤處理。
void test_selector() {
    constexpr std::size_t kSize = 200000;
    // 估計的錯位比例應接近產生資料時的設定
    for (double moved : {0.0, 0.01, 0.1, 0.3}) {
        GeneratorConfig config;
        config.perturbation = moved;
        double total = 0.0;
        for (std::uint64_t seed = 1; seed <= 10; ++seed) {
            const Values v =
                generate_dataset(Distribution::NearlySorted, kSize, seed, 0, 0, config).values;
            total += profile_data(v.data(), v.size()).disorder;
        }
        CHECK(std::abs(total / 10.0 - moved) < 0.005 + 0.1 * moved);
    }
    const Values random = generate_dataset(Distribution::Random, kSize, 1, 0, 0, {}).values;
    const DataProfile shuffled = profile_data(random.data(), random.size());
    CHECK(shuffled.disorder > 0.6 && !shuffled.few_distinct());
    Values ordered = random;
    std::sort(ordered.begin(), ordered.end());
    // 山形與完全反向的資料雖然不是升序，但相鄰元素仍有規律，錯位比例應接近 0。
    Values mountain = ordered;
    std::reverse(mountain.begin() + kSize / 2, mountain.end());
    CHECK(profile_data(mountain.data(), mountain.size()).disorder < 0.01);
    std::reverse(ordered.begin(), ordered.end());
    CHECK(profile_data(ordered.data(), ordered.size()).disorder == 0.0);
    Values repeated = generate_dataset(Distribution::HighlyDuplicate, kSize, 1, 0, 0, {}).values;
    CHECK(profile_data(repeated.data(), repeated.size()).few_distinct());
    std::sort(repeated.begin(), repeated.end());

    // 以人造的成本表檢查，因此每個預期結果都能手算。
    const CostModel model(make_calibration(20.0));
    const DataProfile messy{10000, 1.0, 1.0};
    // 校準點之間以對數內插：1 與 100 的中點為 10
    CHECK(std::abs(model.estimate("QuickSort", "sort", messy, Objective::Time) - 10.0) < 1e-9);
    CHECK(std::abs(model.estimate("QuickSort", "sort", messy, Objective::Energy) - 200.0) < 1e-6);
    CHECK(std::abs(model.estimate("QuickSort", "sort", {1000000, 1.0, 1.0}, Objective::Time) -
                   1000.0) < 1e-6);  // 外插
    CHECK(std::abs(model.estimate("QuickSort", "sort", {1000, 0.1, 1.0}, Objective::Time) - 2.0) <
          1e-9);
    CHECK(model.choose_sort(messy).structure == "QuickSort");
    CHECK(model.choose_sort({10000, 0.0, 1.0}).structure == "MergeSort");
    CHECK(model.choose_sort({10000, 1.0, 0.1}).structure == "QuickSort");
    // 已排序的重複資料仍應避開快速排序
    CHECK(model.choose_sort(profile_data(repeated.data(), repeated.size())).structure ==
          "MergeSort");
    // 平衡點：(100 - 10) / (0.1 - 0.01) = 1000 次查詢
    CHECK(model.choose_index(messy, 990).structure == "BinarySearch");
    CHECK(model.choose_index(messy, 1010).structure == "HashTable");
    // 雜湊表功率加倍時，能量目標的平衡點延後為 (200 - 10) / (0.1 - 0.02) = 2375
    const CostModel hungry(make_calibration(40.0));
    CHECK(hungry.choose_index(messy, 2000).structure == "HashTable");
    CHECK(hungry.choose_index(messy, 2000, Objective::Energy).structure == "BinarySearch");
    CHECK(hungry.choose_index(messy, 2500, Objective::Energy).structure == "HashTable");

    // 不論選到哪一種演算法，排序與查詢的結果都必須正確。
    for (const Values& input : make_inputs()) {
        Values expected = input;
        std::sort(expected.begin(), expected.end());
        Values data = input;
        auto_sort(data, model);
        CHECK(data == expected);
        for (double queries : {0.0, 1e9}) {
            const AutoIndex index(input, queries, model);
            CHECK(std::all_of(input.begin(), input.end(),
                              [&](std::int64_t v) { return index.contains(v); }));
            CHECK(index.contains(987654321) ==
                  std::binary_search(expected.begin(), expected.end(), 987654321));
        }
    }

    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "algorithm_selector_test.csv";
    model.save(path);
    CHECK(std::abs(CostModel::load(path).estimate("MergeSort", "sort", messy, Objective::Energy) -
                   400.0) < 1e-4);
    std::filesystem::remove(path);

    std::vector<CalibrationPoint> broken = make_calibration(20.0);
    broken.erase(broken.begin());  // 2 x 2 格點缺一角
    CHECK(rejected([&] { CostModel incomplete(broken); }));
    CHECK(rejected([] { CostModel empty(std::vector<CalibrationPoint>{}); }));
    CHECK(rejected([&] { model.choose_index(messy, -1.0); }));
    CHECK(rejected([&] {
        CostModel(make_calibration(0.0)).choose_index(messy, 1.0, Objective::Energy);
    }));
}

// 隨機插入、刪除與範圍查詢，逐步與 std::multiset 比對。
// key_limit 越小，鍵越容易重複；verify 為各結構額外的檢查，例如紅黑樹的性質。
template <typename Index, typename Verify>
void check_dynamic(Index& index, std::int64_t key_limit, std::uint64_t seed, Verify verify) {
    std::mt19937_64 engine(seed);
    std::uniform_int_distribution<std::int64_t> key(-key_limit, key_limit);
    std::multiset<std::int64_t> expected;
    bool all_match = true;
    for (int step = 0; step < 6000; ++step) {
        // 先以插入為主，後半以刪除為主，確保也會走到刪空的情況。
        const bool insert = engine() % 10 < (step < 3000 ? 7u : 2u);
        const std::int64_t value = key(engine);
        if (insert) {
            index.insert(value);
            expected.insert(value);
        } else {
            const auto found = expected.find(value);
            all_match = all_match && index.erase(value) == (found != expected.end());
            if (found != expected.end()) {
                expected.erase(found);
            }
        }
        all_match = all_match && index.contains(value) == (expected.count(value) != 0);
        if (step % 20 == 0) {
            const std::int64_t other = key(engine);
            const std::int64_t low = std::min(value, other);
            const std::int64_t high = std::max(value, other);
            std::uint64_t total = 0;
            for (auto it = expected.lower_bound(low); it != expected.upper_bound(high); ++it) {
                total += static_cast<std::uint64_t>(*it);
            }
            all_match = all_match && index.sum_range(low, high) == total;
            all_match = all_match && verify(expected);
        }
    }
    // 最後逐一刪到清空，確認刪除後的結構始終正確。
    while (!expected.empty()) {
        all_match = all_match && index.erase(*expected.begin());
        expected.erase(expected.begin());
        all_match = all_match && verify(expected);
    }
    CHECK(all_match);
    CHECK(!index.erase(0));
    CHECK(index.sum_range(-key_limit, key_limit) == 0);
}

// 動態操作的正確性、工作負載的產生方式，以及動態成本模型。
void test_dynamic() {
    const auto unique = [](const std::multiset<std::int64_t>& values) {
        return std::set<std::int64_t>(values.begin(), values.end()).size();
    };
    for (std::int64_t limit : {3, 50, 1000}) {
        for (std::uint64_t seed : {1, 2, 3}) {
            for (NodeLayout layout : {NodeLayout::Sequential, NodeLayout::Scattered}) {
                RedBlackTree tree(6000, layout);
                check_dynamic(tree, limit, seed, [&](const auto& expected) {
                    return tree.is_valid() && tree.unique_size() == unique(expected);
                });
                HashTable table(6000, layout);
                check_dynamic(table, limit, seed, [&](const auto& expected) {
                    return table.unique_size() == unique(expected);
                });
            }
            SortedArray array(6000);
            check_dynamic(array, limit, seed,
                          [&](const auto& expected) { return array.size() == expected.size(); });
            for (NodeSource source : {NodeSource::Heap, NodeSource::Pool}) {
                StdMap map(6000, source);
                check_dynamic(map, limit, seed, [&](const auto& expected) {
                    return map.unique_size() == unique(expected);
                });
                StdUnorderedMap unordered(6000, source);
                check_dynamic(unordered, limit, seed, [&](const auto& expected) {
                    return unordered.unique_size() == unique(expected);
                });
            }
        }
    }

    // 歸還的槽位會被重複使用，不會耗盡。
    MemoryPool pool(16, 2);
    void* first = pool.allocate();
    pool.allocate();
    pool.deallocate(first);
    CHECK(pool.used_slots() == 1);
    CHECK(pool.allocate() == first);

    // 工作負載可重現、比例正確，且各結構得到相同結果。
    const DynamicWorkload workload = generate_workload(2000, 5, {0.5, 0.4, 0.1}, 4000);
    const DynamicWorkload again = generate_workload(2000, 5, {0.5, 0.4, 0.1}, 4000);
    CHECK(workload.initial == again.initial);
    std::map<WorkloadOperation::Kind, int> kinds;
    for (const WorkloadOperation& operation : workload.operations) {
        ++kinds[operation.kind];
    }
    CHECK(kinds[WorkloadOperation::Kind::Lookup] == 2000);
    CHECK(kinds[WorkloadOperation::Kind::Range] == 400);
    CHECK(std::abs(kinds[WorkloadOperation::Kind::Insert] -
                   kinds[WorkloadOperation::Kind::Erase]) <= 1);
    const std::uint64_t digest = measure_dynamic("HashTable", workload, 2).digest;
    for (const std::string& structure : dynamic_structures()) {
        const DynamicResult result = measure_dynamic(structure, workload, 1);
        CHECK(result.digest == digest);
        CHECK(result.ns_per_operation > 0.0);
    }
    CHECK(rejected([] { generate_workload(10, 1, {0.5, 0.4, 0.0}, 10); }));
    CHECK(rejected([] { generate_workload(10, 1, {1.1, -0.1, 0.0}, 10); }));
    CHECK(rejected([] { generate_workload(0, 1, {1.0, 0.0, 0.0}, 10); }));
    CHECK(rejected([&] { measure_dynamic("Unknown", workload, 1); }));

    // 成本模型：雜湊表單點操作最快但範圍查詢隨 N 增加；排序陣列更新隨 N 增加。
    std::vector<DynamicCostPoint> points;
    for (std::size_t size : {1000, 100000}) {
        const double n = static_cast<double>(size);
        points.push_back({"HashTable", "lookup", size, 10.0});
        points.push_back({"HashTable", "update", size, 20.0});
        points.push_back({"HashTable", "range", size, n});
        points.push_back({"RedBlackTree", "lookup", size, 100.0});
        points.push_back({"RedBlackTree", "update", size, 200.0});
        points.push_back({"RedBlackTree", "range", size, 1000.0});
        points.push_back({"SortedArray", "lookup", size, 50.0});
        points.push_back({"SortedArray", "update", size, n / 10.0});
        points.push_back({"SortedArray", "range", size, 100.0});
    }
    const DynamicCostModel model(points);
    CHECK(model.choose(100000, {0.5, 0.5, 0.0}) == "HashTable");
    CHECK(model.choose(100000, {0.5, 0.4, 0.1}) == "RedBlackTree");
    CHECK(model.choose(100000, {0.9, 0.0, 0.1}) == "SortedArray");
    CHECK(std::abs(model.estimate("HashTable", 10000, {0.0, 0.0, 1.0}) - 10000.0) < 1.0);
    CHECK(std::abs(model.estimate("HashTable", 1000000, {0.0, 0.0, 1.0}) - 1000000.0) < 100.0);
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "dynamic_calibration_test.csv";
    model.save(path);
    CHECK(std::abs(DynamicCostModel::load(path).estimate("SortedArray", 5000, {0.2, 0.6, 0.2}) -
                   model.estimate("SortedArray", 5000, {0.2, 0.6, 0.2})) < 1e-3);
    std::filesystem::remove(path);
    points.pop_back();
    CHECK(rejected([&] { DynamicCostModel incomplete(points); }));
}

}  // namespace

// 用法：unit_tests [測試名稱]；不給名稱則執行全部。
int main(int argc, char* argv[]) {
    enable_utf8_console();
    const std::vector<std::pair<std::string, std::function<void()>>> tests = {
        {"linear", test_linear_structures},
        {"search", test_search_structures},
        {"sort", test_sorting},
        {"memory_pool", test_memory_pool},
        {"data_generator", test_data_generator},
        {"runner", test_runner_and_statistics},
        {"options", test_options},
        {"selector", test_selector},
        {"dynamic", test_dynamic},
    };
    const std::string selected = argc > 1 ? argv[1] : "";
    std::size_t executed = 0;
    for (const auto& test : tests) {
        if (!selected.empty() && selected != test.first) {
            continue;
        }
        ++executed;
        const int before = failures;
        try {
            test.second();
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "例外：" << error.what() << std::endl;
        }
        std::cout << (failures == before ? "[ OK ] " : "[FAIL] ") << test.first << std::endl;
    }
    return failures == 0 && executed > 0 ? 0 : 1;
}
