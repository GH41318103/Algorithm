#pragma once

#include <filesystem>
#include <vector>

#include "test_runner.h"

// 寫入失敗時丟出 std::runtime_error。
// 未以 --energy 量測時，能量欄位為 N/A；dram_energy_j 目前固定為 N/A。
void write_records_csv(const std::filesystem::path& path,
                       const std::vector<BenchmarkRecord>& records);
void write_summary_csv(const std::filesystem::path& path,
                       const std::vector<SummaryRecord>& summaries);
