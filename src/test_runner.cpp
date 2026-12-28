// 測試執行器的實作。量測流程見 test_runner.h。
#include "test_runner.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "platform.h"
#include "vtune_marker.h"

namespace {

constexpr double kIdleSeconds = 3.0;      // 每組資料測試前量測閒置功率的時間
constexpr double kMinimumSampleMs = 0.2;  // 唯讀操作每個樣本至少量測這麼久

// 回傳單次操作的平均毫秒數；repeats > 1 只可用於唯讀操作。
double measure_ms(BenchmarkCase& test, const std::string& operation, std::size_t repeats) {
    test.before_run(operation);
    const double start = now_ms();
    for (std::size_t i = 0; i < repeats; ++i) {
        test.run(operation);
    }
    const double stop = now_ms();
    return (stop - start) / static_cast<double>(repeats);
}

// 決定唯讀操作要批次重複幾次，才能讓一個樣本達到 kMinimumSampleMs。
// 先由 1 次開始加倍，直到時間長到足以可靠量測，再依此推算所需的次數。
std::size_t choose_repeats(BenchmarkCase& test, const std::string& operation) {
    if (!test.is_read_only(operation)) {
        return 1;
    }
    std::size_t repeats = 1;
    double elapsed = measure_ms(test, operation, repeats);
    while (elapsed * static_cast<double>(repeats) < kMinimumSampleMs / 10.0 &&
           repeats < 1024) {
        repeats *= 2;
        elapsed = measure_ms(test, operation, repeats);
    }
    return std::max<std::size_t>(
        repeats, static_cast<std::size_t>(std::ceil(kMinimumSampleMs / std::max(elapsed, 1e-6))));
}

// 重複執行操作一段時間，推算單次操作的能量。與計時分開進行，不影響計時結果。
// 單次操作可能比能量計數器的更新間隔還短，因此累積一段時間後再除以執行次數。
EnergyResult measure_energy(BenchmarkCase& test, const std::string& operation,
                            std::size_t repeats, double seconds, double idle_watts,
                            EnergyMeter& meter) {
    double run_ms = 0.0;
    double elapsed_ms = 0.0;
    std::size_t repetitions = 0;
    const double start_joules = meter.package_joules();
    const double start_ms = now_ms();
    do {
        run_ms += measure_ms(test, operation, repeats) * static_cast<double>(repeats);
        repetitions += repeats;
        elapsed_ms = now_ms() - start_ms;
    } while (elapsed_ms < seconds * 1000.0);
    const double joules = meter.package_joules() - start_joules;
    return energy_per_operation(joules, elapsed_ms / 1000.0, run_ms / 1000.0, repetitions,
                                idle_watts);
}

// 各類別的操作數：線性 3 種（建立、走訪、搜尋）、搜尋 2 種（建立、搜尋）、排序 1 種。
// 只用來估計能量量測需要的時間。
std::size_t operation_count(const std::string& category) {
    return category == "Linear" ? 3 : category == "Search" ? 2 : 1;
}

// 在 VTune 與錯誤訊息中顯示的名稱。
std::string section_name(const CaseInfo& info, const Dataset& dataset) {
    return info.category + "/" + info.structure + " [" + to_string(dataset.distribution) +
           ", size=" + std::to_string(dataset.size) + ", seed=" + std::to_string(dataset.seed) +
           "]";
}

}  // namespace

// 截尾中位數：排序後去除頭尾各一個，再取中間值。
// 偶發的干擾只會讓樣本變慢，因此中位數比平均值更能代表正常情況。
double trimmed_median(std::vector<double> samples) {
    if (samples.empty()) {
        throw std::invalid_argument("trimmed_median: 沒有樣本");
    }
    std::sort(samples.begin(), samples.end());
    if (samples.size() >= 3) {
        samples.erase(samples.begin());
        samples.pop_back();
    }
    const std::size_t middle = samples.size() / 2;
    return samples.size() % 2 == 1 ? samples[middle]
                                   : (samples[middle - 1] + samples[middle]) / 2.0;
}

// 由登錄表挑出要執行的演算法：未指定時為 8 種演算法，有指定時則依名稱。
TestRunner::TestRunner(RunnerConfig config) : config_(std::move(config)) {
    for (CaseInfo& info : make_all_cases(config_.cases)) {
        const auto& wanted = config_.structures;
        if (wanted.empty() ? !info.optional
                           : std::find(wanted.begin(), wanted.end(), info.structure) !=
                                 wanted.end()) {
            cases_.push_back(std::move(info));
        }
    }
}

// 由外到內依序為資料量、分布、種子、演算法、操作。
// 同一組資料只產生一次，所有演算法使用完全相同的輸入。
std::vector<BenchmarkRecord> TestRunner::run() const {
    std::vector<BenchmarkRecord> records;
    const std::size_t total =
        config_.sizes.size() * config_.distributions.size() * config_.seeds.size();
    std::size_t step = 0;

    std::unique_ptr<EnergyMeter> meter;
    if (config_.measure_energy) {
        meter = std::make_unique<EnergyMeter>();
        std::size_t operations = 0;
        for (const CaseInfo& info : cases_) {
            operations += operation_count(info.category);
        }
        const double seconds =
            static_cast<double>(total) *
            (kIdleSeconds + static_cast<double>(operations * config_.energy_seconds));
        std::cout << "能量量測至少額外需要 " << std::ceil(seconds / 60.0) << " 分鐘\n";
    }

    for (std::size_t size : config_.sizes) {
        for (Distribution distribution : config_.distributions) {
            for (std::uint64_t seed : config_.seeds) {
                std::cout << "[" << ++step << "/" << total << "] size=" << size << " "
                          << to_string(distribution) << " seed=" << seed << std::endl;

                const Dataset dataset =
                    generate_dataset(distribution, size, seed, config_.linear_queries,
                                     config_.index_queries, config_.generator);
                // 先量測閒置時的功率，之後用來計算扣除閒置功耗的淨能量。
                const double idle_watts = meter ? meter->measure_idle_watts(kIdleSeconds) : 0.0;
                // (類別, 操作) -> 第一個演算法得到的結果，供後續演算法比對
                std::map<std::pair<std::string, std::string>, std::uint64_t> expected;

                for (const CaseInfo& info : cases_) {
                    const std::unique_ptr<BenchmarkCase> test = info.create(dataset);
                    const std::string section = section_name(info, dataset);
                    const VtuneTask case_task(section);

                    for (const std::string& operation : test->operations()) {
                        const VtuneTask operation_task(info.structure + "/" + operation);
                        for (std::size_t i = 0; i < config_.warmup; ++i) {
                            measure_ms(*test, operation, 1);
                        }
                        const std::size_t repeats = choose_repeats(*test, operation);
                        std::vector<double> samples;
                        for (std::size_t i = 0; i < config_.iterations; ++i) {
                            samples.push_back(measure_ms(*test, operation, repeats));
                        }

                        const std::uint64_t result = test->result();
                        // 第一個演算法的結果會被記錄下來，之後的演算法都必須與它相同。
                        const auto entry =
                            expected.emplace(std::make_pair(info.category, operation), result);
                        if (entry.first->second != result) {
                            throw std::runtime_error("結果與同類別演算法不一致：" + section +
                                                     " " + operation);
                        }

                        records.push_back({info.category, info.structure, operation, info.variant,
                                           distribution, size, seed, trimmed_median(samples),
                                           test->memory_bytes()});
                        // 能量另外重複執行並量測，不影響上方已完成的計時。
                        if (meter) {
                            records.back().energy = measure_energy(
                                *test, operation, repeats,
                                static_cast<double>(config_.energy_seconds), idle_watts, *meter);
                        }
                    }
                }
            }
        }
    }
    return records;
}

// 彙整：將相同演算法、操作、分布與資料量的各種子合併為一筆，計算平均、最小與最大值。
// index 記錄每種組合在 summaries 中的位置，輸出順序因此與執行順序相同。
std::vector<SummaryRecord> summarize(const std::vector<BenchmarkRecord>& records) {
    std::vector<SummaryRecord> summaries;
    std::map<std::tuple<std::string, std::string, Distribution, std::size_t>, std::size_t> index;

    for (const BenchmarkRecord& r : records) {
        const auto key = std::make_tuple(r.structure, r.operation, r.distribution, r.size);
        const auto inserted = index.emplace(key, summaries.size());
        if (inserted.second) {
            summaries.push_back({r.category, r.structure, r.operation, r.variant, r.distribution,
                                 r.size, 0, 0.0, r.median_ms, r.median_ms, 0.0});
        }
        // 先累加總和，最後再除以種子數
        SummaryRecord& s = summaries[inserted.first->second];
        ++s.seed_count;
        s.average_ms += r.median_ms;
        s.min_ms = std::min(s.min_ms, r.median_ms);
        s.max_ms = std::max(s.max_ms, r.median_ms);
        s.average_memory_bytes += static_cast<double>(r.memory_bytes);
        if (r.energy) {
            const double net = r.energy->net_joules;
            const double package = r.energy->package_joules;
            if (s.energy_count == 0) {
                s.min_net_joules = s.max_net_joules = net;
                s.min_package_joules = s.max_package_joules = package;
            }
            s.min_net_joules = std::min(s.min_net_joules, net);
            s.max_net_joules = std::max(s.max_net_joules, net);
            s.min_package_joules = std::min(s.min_package_joules, package);
            s.max_package_joules = std::max(s.max_package_joules, package);
            s.average_net_joules += net;
            s.average_package_joules += package;
            ++s.energy_count;
        }
    }
    for (SummaryRecord& s : summaries) {
        s.average_ms /= static_cast<double>(s.seed_count);
        s.average_memory_bytes /= static_cast<double>(s.seed_count);
        if (s.energy_count > 0) {
            s.average_net_joules /= static_cast<double>(s.energy_count);
            s.average_package_joules /= static_cast<double>(s.energy_count);
        }
    }
    return summaries;
}
