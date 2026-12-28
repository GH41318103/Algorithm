// 自動選擇演算法的校準與驗證程式。選擇的原理見 algorithm_selector.h。
//
// 運作原理
//   calibrate  量測各演算法在多種資料量與錯位比例下的時間，存成成本表。
//   evaluate   產生校準時沒用過的資料，先讓模型選擇，再實際執行所有候選者，
//              檢查選到的是否真的最快。驗證資料與校準資料分開，才能確認模型
//              不是只記住看過的答案。
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "algorithm_selector.h"
#include "benchmark_case.h"
#include "platform.h"
#include "test_runner.h"

namespace {

// 參與選擇的候選者，以及驗證時採用的查詢次數。
const std::vector<std::string> kSorts = {"QuickSort", "MergeSort"};
const std::vector<std::string> kIndexes = {"HashTable", "RedBlackTree", "BinarySearch"};
const std::vector<std::size_t> kQueryCounts = {1000, 30000, 300000, 1000000};
constexpr std::size_t kCalibrationQueries = 100000;

const char* const kHelp = R"(用法：auto_select <命令> [選項]

  calibrate            量測這台電腦的成本，寫入校準檔（約 5 分鐘）
  evaluate             以校準時沒用過的資料驗證選擇結果（約 5 分鐘）

  --energy             calibrate：加測功率；evaluate：改為驗證能量
  --calibration PATH   校準檔（預設 results/selector_calibration.csv）
  --output PATH        驗證結果（預設 results/selector_evaluation.csv，
                       加上 --energy 則為 results/selector_evaluation_energy.csv）
)";

// 校準與能量驗證共用的設定。時間以多次量測的截尾中位數為準，次數較少以縮短總時間。
RunnerConfig base_config() {
    RunnerConfig config;
    config.structures = kSorts;
    config.structures.insert(config.structures.end(), kIndexes.begin(), kIndexes.end());
    config.index_queries = kCalibrationQueries;
    config.linear_queries = 1;
    config.iterations = 3;
    config.warmup = 1;
    return config;
}

// ---- 校準 ----

// 校準：量測七種資料型態 x 五種資料量，每格取兩個種子的平均。
void calibrate(const std::filesystem::path& path, bool energy) {
    struct Pattern {
        Distribution distribution;
        double disorder;
    };
    const std::vector<Pattern> patterns = {
        {Distribution::NearlySorted, 0.003}, {Distribution::NearlySorted, 0.01},
        {Distribution::NearlySorted, 0.03},  {Distribution::NearlySorted, 0.1},
        {Distribution::NearlySorted, 0.3},   {Distribution::Random, 1.0},
        {Distribution::HighlyDuplicate, 1.0}};

    // 先量功率：功率隨資料量變化不大，因此只在 100 萬筆量測，並對三種分布平均。
    std::map<std::pair<std::string, std::string>, double> watts;
    if (energy) {
        RunnerConfig config = base_config();
        config.sizes = {1000000};
        config.seeds = {42};
        config.distributions = {Distribution::Random, Distribution::NearlySorted,
                                Distribution::HighlyDuplicate};
        config.measure_energy = true;
        for (const BenchmarkRecord& r : TestRunner(config).run()) {
            watts[{r.structure, r.operation}] +=
                r.energy->package_joules / (r.median_ms / 1000.0) / 3.0;
        }
    }

    std::vector<CalibrationPoint> points;
    for (const Pattern& pattern : patterns) {
        RunnerConfig config = base_config();
        config.sizes = {20000, 100000, 500000, 2000000, 5000000};
        config.seeds = {42, 100};
        config.distributions = {pattern.distribution};
        config.generator.perturbation = pattern.disorder;
        for (const SummaryRecord& s : summarize(TestRunner(config).run())) {
            // 搜尋量到的是 10 萬次的總時間，除以次數得到單次成本；其他操作不必換算。
            const double per = s.operation == "search" ? kCalibrationQueries : 1.0;
            const auto power = watts.find({s.structure, s.operation});
            points.push_back({s.structure, s.operation,
                              pattern.distribution == Distribution::HighlyDuplicate,
                              pattern.disorder, s.size, s.average_ms / per,
                              power == watts.end() ? 0.0 : power->second});
        }
    }
    CostModel(std::move(points)).save(path);
    std::cout << "已輸出 " << path.string() << '\n';
}

// ---- 驗證 ----

// 一個工作項目：各候選演算法的實測成本，以及自動選擇的結果。
struct Outcome {
    std::string pattern;
    std::size_t size;
    std::uint64_t seed;
    std::string task;  // sort 或 index
    std::size_t queries;
    DataProfile profile;
    std::string chosen;
    double overhead;  // 抽樣與估計本身的成本
    std::map<std::string, double> costs;

    // 所有候選者中最低的成本，作為比較的基準。
    double best() const {
        return std::min_element(costs.begin(), costs.end(), [](const auto& a, const auto& b) {
                   return a.second < b.second;
               })->second;
    }
    // 自動選擇的實際成本 = 所選演算法的成本 + 觀察與選擇花費的時間。
    double automatic() const { return costs.at(chosen) + overhead; }
};

// 輸出每個工作的選擇與各候選者的成本；不適用的欄位留空。
void write_outcomes(const std::filesystem::path& path, const std::vector<Outcome>& outcomes,
                    const std::string& unit) {
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
    std::ofstream file(path);
    file << "pattern,size,seed,task,queries,estimated_disorder,distinct_ratio,chosen,overhead_"
         << unit << ",auto_" << unit;
    for (const auto* names : {&kSorts, &kIndexes}) {
        for (const std::string& name : *names) {
            file << ',' << name << '_' << unit;
        }
    }
    file << '\n' << std::setprecision(7);
    for (const Outcome& o : outcomes) {
        file << o.pattern << ',' << o.size << ',' << o.seed << ',' << o.task << ',' << o.queries
             << ',' << o.profile.disorder << ',' << o.profile.distinct_ratio << ',' << o.chosen
             << ',' << o.overhead << ',' << o.automatic();
        for (const auto* names : {&kSorts, &kIndexes}) {
            for (const std::string& name : *names) {
                file << ',';
                const auto cost = o.costs.find(name);
                if (cost != o.costs.end()) {
                    file << cost->second;
                }
            }
        }
        file << '\n';
    }
    file.close();
    if (!file) {
        throw std::runtime_error("無法寫入 " + path.string());
    }
    std::cout << "已輸出 " << path.string() << '\n';
}

// 統計選中最佳者的次數，以及各策略相對最佳解的倍率。
// 倍率取幾何平均，才不會被少數極大的數值主導。
void print_report(const std::vector<Outcome>& outcomes) {
    for (const std::string task : {"sort", "index"}) {
        std::size_t count = 0;
        std::size_t hits = 0;
        std::map<std::string, std::vector<double>> ratios;  // 策略 -> 相對最佳解的倍率
        for (const Outcome& o : outcomes) {
            if (o.task != task) {
                continue;
            }
            ++count;
            hits += o.costs.at(o.chosen) == o.best() ? 1 : 0;
            ratios["自動選擇"].push_back(o.automatic() / o.best());
            for (const auto& cost : o.costs) {
                ratios["固定 " + cost.first].push_back(cost.second / o.best());
            }
        }
        std::cout << '\n' << (task == "sort" ? "排序" : "建立索引並查詢") << "：" << count
                  << " 個工作，選中最佳者 " << hits << " 個\n";
        for (const auto& entry : ratios) {
            double log_sum = 0.0;
            for (double r : entry.second) {
                log_sum += std::log(r);
            }
            std::cout << "  " << entry.first << "：成本為最佳解的 " << std::fixed
                      << std::setprecision(2)
                      << std::exp(log_sum / static_cast<double>(entry.second.size()))
                      << " 倍（幾何平均），最差 "
                      << *std::max_element(entry.second.begin(), entry.second.end()) << " 倍\n";
        }
    }
}

// 量測三次取截尾中位數，也就是中間的那一次。
double measure(BenchmarkCase& test, const std::string& operation) {
    std::vector<double> samples;
    for (int i = 0; i < 3; ++i) {
        test.before_run(operation);
        const double start = now_ms();
        test.run(operation);
        samples.push_back(now_ms() - start);
    }
    return trimmed_median(samples);
}

// 驗證用的資料型態。前六種可用於任何大小；其餘會讓快速排序退化為 O(N^2)，只測小資料量。
Dataset make_pattern(const std::string& pattern, std::size_t size, std::uint64_t seed) {
    const std::size_t queries = kQueryCounts.back();
    GeneratorConfig config;
    if (pattern == "random") {
        return generate_dataset(Distribution::Random, size, seed, 1, queries, config);
    }
    if (pattern == "duplicate" || pattern == "zipf" || pattern == "sorted_duplicate") {
        config.duplicate_mode = pattern == "zipf" ? DuplicateMode::Zipf : DuplicateMode::Uniform;
        Dataset d =
            generate_dataset(Distribution::HighlyDuplicate, size, seed, 1, queries, config);
        if (pattern == "sorted_duplicate") {
            std::sort(d.values.begin(), d.values.end());
        }
        return d;
    }
    if (pattern.rfind("moved_", 0) == 0) {
        config.perturbation = std::stod(pattern.substr(6)) / 100.0;
        return generate_dataset(Distribution::NearlySorted, size, seed, 1, queries, config);
    }
    config.perturbation = 0.0;
    Dataset d = generate_dataset(Distribution::NearlySorted, size, seed, 1, queries, config);
    if (pattern == "reversed") {
        std::reverse(d.values.begin(), d.values.end());
    } else if (pattern == "mountain") {
        // 前半遞增、後半遞減的山形資料。
        std::reverse(d.values.begin() + static_cast<std::ptrdiff_t>(size / 2), d.values.end());
    } else if (pattern != "sorted") {
        throw std::logic_error("未知的資料型態：" + pattern);
    }
    return d;
}

// 以時間驗證：先由模型選擇，再實際量測所有候選者。
std::vector<Outcome> evaluate_time(const CostModel& model) {
    const std::vector<std::string> common = {"random",   "moved_0.5", "moved_5",
                                             "moved_15", "duplicate", "zipf"};
    const std::vector<std::string> degenerate = {"sorted", "reversed", "mountain",
                                                 "sorted_duplicate"};
    const std::vector<CaseInfo> cases = make_all_cases({});
    std::vector<Outcome> outcomes;

    for (std::size_t size : {35000, 150000, 700000, 2500000}) {
        std::vector<std::string> patterns = common;
        if (size <= 150000) {
            patterns.insert(patterns.end(), degenerate.begin(), degenerate.end());
        }
        for (const std::string& pattern : patterns) {
            for (std::uint64_t seed : {7, 31, 1234}) {
                std::cout << "size=" << size << ' ' << pattern << " seed=" << seed << std::endl;
                Dataset dataset = make_pattern(pattern, size, seed);
                const std::vector<std::int64_t> queries = dataset.index_queries;

                std::vector<Outcome> group;
                // group[0] 為排序，之後依序為各種查詢次數的索引工作。
                const auto select = [&](const std::string& task, std::size_t count) {
                    // 觀察與選擇的時間也要計入，否則會高估自動選擇的效益。
                    const double start = now_ms();
                    const DataProfile profile = profile_data(dataset.values.data(), size);
                    const Choice choice =
                        task == "sort" ? model.choose_sort(profile)
                                       : model.choose_index(profile, static_cast<double>(count));
                    const double overhead = now_ms() - start;
                    group.push_back({pattern, size, seed, task, count, profile, choice.structure,
                                     overhead, {}});
                };
                select("sort", 0);
                for (std::size_t count : kQueryCounts) {
                    select("index", count);
                }

                for (const CaseInfo& info : cases) {
                    if (info.category == "Linear") {
                        continue;
                    }
                    const auto test = info.create(dataset);
                    if (info.category == "Sort") {
                        group[0].costs[info.structure] = measure(*test, "sort");
                        test->result();  // 排序錯誤時丟出例外
                        continue;
                    }
                    // 索引工作的成本 = 建立時間 + 指定次數的查詢時間。
                    const double build = measure(*test, "build");
                    for (std::size_t i = 0; i < kQueryCounts.size(); ++i) {
                        dataset.index_queries.assign(
                            queries.begin(),
                            queries.begin() + static_cast<std::ptrdiff_t>(kQueryCounts[i]));
                        group[i + 1].costs[info.structure] = build + measure(*test, "search");
                    }
                }
                outcomes.insert(outcomes.end(), group.begin(), group.end());
            }
        }
    }
    return outcomes;
}

// 能量以重複執行 2 秒量測，較耗時，因此只涵蓋三種分布與兩種資料量。
// 抽樣本身約數十微秒，低於能量計數器的解析度，其能量不計入。
std::vector<Outcome> evaluate_energy(const CostModel& model) {
    RunnerConfig config = base_config();
    config.sizes = {300000, 3000000};
    config.seeds = {7, 31};
    config.distributions = {Distribution::Random, Distribution::NearlySorted,
                            Distribution::HighlyDuplicate};
    config.measure_energy = true;

    std::map<std::tuple<std::size_t, Distribution, std::uint64_t>,
             std::map<std::pair<std::string, std::string>, double>>
        measured;  // 毫焦耳
    for (const BenchmarkRecord& r : TestRunner(config).run()) {
        measured[{r.size, r.distribution, r.seed}][{r.structure, r.operation}] =
            r.energy->package_joules * 1000.0;
    }

    std::vector<Outcome> outcomes;
    // 能量已全部量測完畢，這裡只重新產生相同的資料，讓模型做選擇。
    for (const auto& [key, energy] : measured) {
        const auto& [size, distribution, seed] = key;
        const Dataset dataset = generate_dataset(distribution, size, seed, 1, 1, config.generator);
        const DataProfile profile = profile_data(dataset.values.data(), size);
        Outcome sort{to_string(distribution), size, seed, "sort", 0, profile,
                     model.choose_sort(profile, Objective::Energy).structure, 0.0, {}};
        for (const std::string& name : kSorts) {
            sort.costs[name] = energy.at({name, "sort"});
        }
        outcomes.push_back(sort);
        for (std::size_t count : kQueryCounts) {
            const double queries = static_cast<double>(count);
            Outcome index{to_string(distribution), size, seed, "index", count, profile,
                          model.choose_index(profile, queries, Objective::Energy).structure, 0.0,
                          {}};
            for (const std::string& name : kIndexes) {
                index.costs[name] = energy.at({name, "build"}) +
                                    energy.at({name, "search"}) * queries / kCalibrationQueries;
            }
            outcomes.push_back(index);
        }
    }
    return outcomes;
}

}  // namespace

// 解析命令與選項，執行校準或驗證。
int main(int argc, char* argv[]) {
    enable_utf8_console();
    try {
        const std::string command = argc > 1 ? argv[1] : "--help";
        if (command == "--help") {
            std::cout << kHelp;
            return 0;
        }
        bool energy = false;
        std::filesystem::path calibration = "results/selector_calibration.csv";
        std::filesystem::path output;
        for (int i = 2; i < argc; ++i) {
            const std::string option = argv[i];
            if (option == "--energy") {
                energy = true;
            } else if ((option == "--calibration" || option == "--output") && i + 1 < argc) {
                (option == "--output" ? output : calibration) = argv[++i];
            } else {
                throw std::invalid_argument("未知或缺少數值的選項：" + option);
            }
        }
        if (command != "calibrate" && command != "evaluate") {
            throw std::invalid_argument("未知的命令：" + command);
        }

        std::cout << pin_to_performance_core() << '\n';
        if (command == "calibrate") {
            calibrate(calibration, energy);
            return 0;
        }
        const CostModel model = CostModel::load(calibration);
        const std::vector<Outcome> outcomes =
            energy ? evaluate_energy(model) : evaluate_time(model);
        if (output.empty()) {
            output = energy ? "results/selector_evaluation_energy.csv"
                            : "results/selector_evaluation.csv";
        }
        write_outcomes(output, outcomes, energy ? "mj" : "ms");
        print_report(outcomes);
        return 0;
    } catch (const std::invalid_argument& error) {
        std::cerr << "參數或資料錯誤：" << error.what() << '\n' << kHelp;
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "執行失敗：" << error.what() << '\n';
        return 1;
    }
}
