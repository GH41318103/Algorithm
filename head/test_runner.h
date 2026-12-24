#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "benchmark_case.h"
#include "data_generator.h"
#include "energy_meter.h"

struct RunnerConfig {
    std::vector<std::size_t> sizes;
    std::vector<std::uint64_t> seeds;
    std::vector<Distribution> distributions;
    std::vector<std::string> structures;  // 空白代表全部
    std::size_t iterations = 10;
    std::size_t warmup = 2;
    std::size_t linear_queries = 32;
    std::size_t index_queries = 100000;
    bool measure_energy = false;
    std::size_t energy_seconds = 2;  // 每個操作為量測能量而重複執行的時間
    GeneratorConfig generator;
    CaseConfig cases;
};

// 單一種子的結果。
struct BenchmarkRecord {
    std::string category;
    std::string structure;
    std::string operation;
    std::string variant;
    Distribution distribution;
    std::size_t size;
    std::uint64_t seed;
    double median_ms;
    std::size_t memory_bytes;
    std::optional<EnergyResult> energy = std::nullopt;
};

// 將各種子的中位數再平均後的結果。
struct SummaryRecord {
    std::string category;
    std::string structure;
    std::string operation;
    std::string variant;
    Distribution distribution;
    std::size_t size;
    std::size_t seed_count;
    double average_ms;
    double min_ms;
    double max_ms;
    double average_memory_bytes;
    // 單次操作的能量，只彙整有量測的種子。net 已扣除閒置功耗，package 未扣除。
    std::size_t energy_count = 0;
    double average_net_joules = 0.0;
    double min_net_joules = 0.0;
    double max_net_joules = 0.0;
    double average_package_joules = 0.0;
    double min_package_joules = 0.0;
    double max_package_joules = 0.0;
};

class TestRunner {
public:
    explicit TestRunner(RunnerConfig config);

    // 執行全部組合。任一演算法的結果與同類別不一致時丟出 std::runtime_error。
    std::vector<BenchmarkRecord> run() const;

private:
    RunnerConfig config_;
    std::vector<CaseInfo> cases_;
};

// 去除一個最大值與一個最小值（樣本數 >= 3 時）後取中位數。
double trimmed_median(std::vector<double> samples);

std::vector<SummaryRecord> summarize(const std::vector<BenchmarkRecord>& records);
