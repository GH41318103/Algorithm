// 動態工作負載的評測、校準與自動選擇驗證。工作負載的內容見 dynamic_workload.h。
//
// 運作原理
//   run        以三種操作比例、四種資料量，比較自製結構與標準函式庫。
//   calibrate  分別量測「只查詢」「只更新」「只範圍查詢」的單價，存成成本表。
//   evaluate   以校準時沒用過的資料量與比例，檢查由單價推算的選擇是否正確。
#include <algorithm>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "dynamic_workload.h"
#include "platform.h"

namespace {

const char* const kHelp = R"(用法：dynamic_benchmark <命令> [選項]

  run                  比較各結構在不同操作比例下的速度（約 5 分鐘）
  calibrate            量測每種操作的成本，寫入校準檔（約 2 分鐘）
  evaluate             以校準時沒用過的資料量與比例驗證自動選擇（約 3 分鐘）

  --quick              只用小資料量，檢查流程用
  --calibration PATH   校準檔（預設 dowlond/dynamic_calibration.csv）
  --output PATH        run 預設 dowlond/dynamic_workload.csv，
                       evaluate 預設 dowlond/dynamic_evaluation.csv
)";

// 有名稱的操作比例，名稱會寫入 CSV。
struct NamedMix {
    std::string name;
    OperationMix mix;
};

// 命令列的設定。
struct Settings {
    bool quick = false;
    std::filesystem::path calibration = "dowlond/dynamic_calibration.csv";
    std::filesystem::path output;
};

std::ofstream open_output(const std::filesystem::path& path) {
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
    std::ofstream file(path);
    file << std::setprecision(8);
    if (!file) {
        throw std::runtime_error("無法寫入 " + path.string());
    }
    return file;
}

void close_output(std::ofstream& file, const std::filesystem::path& path) {
    file.close();
    if (!file) {
        throw std::runtime_error("寫入失敗 " + path.string());
    }
    std::cout << "已輸出 " << path.string() << '\n';
}

// 量測指定的結構，並確認所有操作結果一致。
std::map<std::string, double> measure_all(const std::vector<std::string>& structures,
                                          const DynamicWorkload& workload,
                                          std::size_t iterations) {
    std::map<std::string, double> costs;
    std::uint64_t expected = 0;
    for (const std::string& structure : structures) {
        const DynamicResult result = measure_dynamic(structure, workload, iterations);
        if (costs.empty()) {
            expected = result.digest;
        } else if (result.digest != expected) {
            throw std::runtime_error("結果與其他結構不一致：" + structure);
        }
        costs[structure] = result.ns_per_operation;
    }
    return costs;
}

// 評測：每種組合使用 5 個種子，每種結構執行完全相同的操作。
void run(const Settings& settings) {
    const std::vector<NamedMix> mixes = {{"lookup_heavy", {0.9, 0.1, 0.0}},
                                         {"update_heavy", {0.5, 0.5, 0.0}},
                                         {"update_range", {0.5, 0.4, 0.1}}};
    std::vector<std::size_t> sizes = {1000, 10000, 100000, 1000000};
    if (settings.quick) {
        sizes = {1000, 10000};
    }
    std::ofstream file = open_output(settings.output);
    file << "workload,lookup,update,range,size,seed,structure,ns_per_operation\n";
    for (std::size_t size : sizes) {
        for (std::uint64_t seed : {42, 100, 777, 2026, 99999}) {
            std::cout << "size=" << size << " seed=" << seed << std::endl;
            for (const NamedMix& item : mixes) {
                const DynamicWorkload workload = generate_workload(size, seed, item.mix, 5000);
                for (const auto& [structure, cost] :
                     measure_all(dynamic_structures(), workload, 5)) {
                    file << item.name << ',' << item.mix.lookup << ',' << item.mix.update << ','
                         << item.mix.range << ',' << size << ',' << seed << ',' << structure
                         << ',' << cost << '\n';
                }
            }
        }
    }
    close_output(file, settings.output);
}

// 校準：每次只執行一種操作，得到單純的單價，取三個種子的平均。
void calibrate(const Settings& settings) {
    struct Pure {
        std::string operation;
        OperationMix mix;
        std::size_t count;
    };
    // 雜湊表的範圍查詢需掃描全部資料，因此減少次數。
    const std::vector<Pure> pure = {{"lookup", {1.0, 0.0, 0.0}, 5000},
                                    {"update", {0.0, 1.0, 0.0}, 5000},
                                    {"range", {0.0, 0.0, 1.0}, 300}};
    std::vector<std::size_t> sizes = {1000, 10000, 100000, 1000000};
    if (settings.quick) {
        sizes = {1000, 10000};
    }
    const std::vector<std::uint64_t> seeds = {42, 100, 777};
    std::vector<DynamicCostPoint> points;
    for (std::size_t size : sizes) {
        std::cout << "校準 size=" << size << std::endl;
        for (const Pure& item : pure) {
            std::map<std::string, double> totals;
            for (std::uint64_t seed : seeds) {
                const DynamicWorkload workload =
                    generate_workload(size, seed, item.mix, item.count);
                for (const auto& [structure, cost] :
                     measure_all(DynamicCostModel::candidates(), workload, 5)) {
                    totals[structure] += cost / static_cast<double>(seeds.size());
                }
            }
            for (const auto& [structure, cost] : totals) {
                points.push_back({structure, item.operation, size, cost});
            }
        }
    }
    DynamicCostModel(std::move(points)).save(settings.calibration);
    std::cout << "已輸出 " << settings.calibration.string() << '\n';
}

// 驗證：由模型選擇，再實際量測所有候選者，比較所選者與最快者的差距。
void evaluate(const Settings& settings) {
    const DynamicCostModel model = DynamicCostModel::load(settings.calibration);
    const std::vector<OperationMix> mixes = {
        {0.98, 0.02, 0.0},  {0.8, 0.2, 0.0},   {0.3, 0.7, 0.0},    {0.8, 0.199, 0.001},
        {0.8, 0.19, 0.01},  {0.95, 0.0, 0.05}, {0.898, 0.002, 0.1}, {0.6, 0.35, 0.05},
        {0.2, 0.6, 0.2}};
    std::vector<std::size_t> sizes = {3000, 30000, 300000, 700000};
    if (settings.quick) {
        sizes = {3000};
    }

    std::ofstream file = open_output(settings.output);
    file << "lookup,update,range,size,seed,chosen,best,ratio";
    for (const std::string& structure : DynamicCostModel::candidates()) {
        file << ',' << structure;
    }
    file << '\n';

    std::size_t total = 0;
    std::size_t optimal = 0;
    std::map<std::string, std::vector<double>> ratios;  // 策略 -> 相對最佳解的倍率
    for (std::size_t size : sizes) {
        for (std::uint64_t seed : {7, 31337}) {
            std::cout << "驗證 size=" << size << " seed=" << seed << std::endl;
            for (const OperationMix& mix : mixes) {
                const DynamicWorkload workload = generate_workload(size, seed, mix, 5000);
                const std::map<std::string, double> costs =
                    measure_all(DynamicCostModel::candidates(), workload, 5);
                // costs 為「結構 -> 成本」的對照表，取成本最低的一項。
                const auto best = std::min_element(
                    costs.begin(), costs.end(),
                    [](const auto& a, const auto& b) { return a.second < b.second; });
                const std::string chosen = model.choose(size, mix);
                ++total;
                optimal += chosen == best->first ? 1 : 0;
                ratios["自動選擇"].push_back(costs.at(chosen) / best->second);
                file << mix.lookup << ',' << mix.update << ',' << mix.range << ',' << size << ','
                     << seed << ',' << chosen << ',' << best->first << ','
                     << costs.at(chosen) / best->second;
                for (const std::string& structure : DynamicCostModel::candidates()) {
                    ratios["固定 " + structure].push_back(costs.at(structure) / best->second);
                    file << ',' << costs.at(structure);
                }
                file << '\n';
            }
        }
    }
    close_output(file, settings.output);
    std::cout << "選中最快者：" << optimal << "/" << total << '\n';
    for (const auto& [name, values] : ratios) {
        double sum = 0.0;
        for (double value : values) {
            sum += value;
        }
        std::cout << name << "：平均 " << sum / static_cast<double>(values.size()) << "，最差 "
                  << *std::max_element(values.begin(), values.end()) << '\n';
    }
}

}  // namespace

// 解析命令與選項，執行對應的工作。
int main(int argc, char* argv[]) {
    enable_utf8_console();
    try {
        const std::string command = argc > 1 ? argv[1] : "--help";
        if (command == "--help" || command == "-h") {
            std::cout << kHelp;
            return 0;
        }
        Settings settings;
        settings.output = command == "evaluate" ? "dowlond/dynamic_evaluation.csv"
                                                : "dowlond/dynamic_workload.csv";
        for (int i = 2; i < argc; ++i) {
            const std::string name = argv[i];
            if (name == "--quick") {
                settings.quick = true;
            } else if (name == "--calibration" && i + 1 < argc) {
                settings.calibration = argv[++i];
            } else if (name == "--output" && i + 1 < argc) {
                settings.output = argv[++i];
            } else {
                throw std::invalid_argument("未知的參數或缺少數值：" + name);
            }
        }
        if (command != "run" && command != "calibrate" && command != "evaluate") {
            throw std::invalid_argument("未知的命令：" + command);
        }
        std::cout << pin_to_performance_core() << '\n';
        if (command == "run") {
            run(settings);
        } else if (command == "calibrate") {
            calibrate(settings);
        } else {
            evaluate(settings);
        }
        return 0;
    } catch (const std::invalid_argument& error) {
        std::cerr << "參數錯誤：" << error.what() << "\n使用 --help 查看說明。\n";
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "執行失敗：" << error.what() << '\n';
        return 1;
    }
}
