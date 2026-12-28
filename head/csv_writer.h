#pragma once

#include <filesystem>
#include <vector>

#include "test_runner.h"

// 將評測結果寫成 CSV（以逗號分隔欄位的文字檔），供試算表、繪圖腳本與展示網頁讀取。
// records 為每個種子一列，summary 為各種子彙整後一列。
//
// 寫入失敗時丟出 std::runtime_error。
// 未以 --energy 量測時，能量欄位為 N/A；dram_energy_j 目前固定為 N/A。
void write_records_csv(const std::filesystem::path& path,
                       const std::vector<BenchmarkRecord>& records);
void write_summary_csv(const std::filesystem::path& path,
                       const std::vector<SummaryRecord>& summaries);
