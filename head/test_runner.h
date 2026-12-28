#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "benchmark_case.h"
#include "data_generator.h"
#include "energy_meter.h"

// 測試執行器：依序執行「資料量 x 分布 x 種子 x 演算法 x 操作」的所有組合。
//
// 單一操作的量測流程
//   1. 暖機：先執行幾次不計時，讓快取與分支預測進入穩定狀態。
//   2. 計時：重複執行多次，每次記錄一個樣本。
//      極短的唯讀操作會批次重複執行，再除以次數，避免受限於計時器的解析度。
//   3. 截尾中位數：去除最大與最小值後取中位數，降低系統排程等偶發干擾的影響。
//   4. 驗證：結果必須與同類別的其他演算法相同，否則立即停止。
//
// 各種子分別得到一筆中位數，最後再取平均，並保留最小與最大值以顯示變動範圍。
//
// 執行的設定，由命令列參數產生。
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
