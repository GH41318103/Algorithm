#pragma once

#include <filesystem>
#include <string>

#include "test_runner.h"

struct Options {
    RunnerConfig runner;
    std::filesystem::path output = "dowlond/benchmark_results.csv";
    bool pin_core = true;
    bool show_help = false;
};

// 解析命令列；參數錯誤時丟出 std::invalid_argument。
Options parse_options(int argc, const char* const* argv);

std::string help_text();
