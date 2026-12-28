// 命令列參數的解析。
//
// 運作原理
//   參數以「名稱 數值」成對出現，例如 --sizes 20000,50000。
//   parse_options 逐一讀出名稱與數值，交給 apply_option 寫入對應的設定；
//   每種數值由專屬的 parse_ 函式轉換並檢查，不合理的內容一律丟出例外，不會帶著錯誤執行。
#include "options.h"

#include <algorithm>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace {

// 以指定的字元切開文字，略過空白的項目。
std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    std::stringstream stream(text);
    std::string part;
    while (std::getline(stream, part, separator)) {
        if (!part.empty()) {
            parts.push_back(part);
        }
    }
    if (parts.empty()) {
        throw std::invalid_argument("清單不可為空");
    }
    return parts;
}

std::uint64_t parse_integer(const std::string& text) {
    // std::stoull 會接受負號，因此先確認全為數字
    if (text.empty() || !std::all_of(text.begin(), text.end(),
                                     [](char c) { return c >= '0' && c <= '9'; })) {
        throw std::invalid_argument("不是有效的非負整數：" + text);
    }
    try {
        return std::stoull(text);
    } catch (const std::out_of_range&) {
        throw std::invalid_argument("整數過大：" + text);
    }
}

std::size_t parse_positive(const std::string& text) {
    const std::uint64_t value = parse_integer(text);
    if (value == 0) {
        throw std::invalid_argument("數值必須大於 0");
    }
    return static_cast<std::size_t>(value);
}

// 資料量的上限來自記憶體池，它以 32 位元整數記錄槽位編號。
std::size_t parse_size(const std::string& text) {
    const std::size_t size = parse_positive(text);
    if (size > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("資料量過大：" + text);
    }
    return size;
}

// 以下三個函式將每個選項轉成文字後比對，名稱因此只在 to_string() 定義一次。
Distribution parse_distribution(const std::string& text) {
    for (Distribution d : {Distribution::Random, Distribution::NearlySorted,
                           Distribution::HighlyDuplicate}) {
        if (text == to_string(d)) {
            return d;
        }
    }
    throw std::invalid_argument("未知的資料分布：" + text);
}

PivotStrategy parse_pivot(const std::string& text) {
    for (PivotStrategy p :
         {PivotStrategy::First, PivotStrategy::Middle, PivotStrategy::MedianOfThree}) {
        if (text == to_string(p)) {
            return p;
        }
    }
    throw std::invalid_argument("未知的 pivot 策略：" + text);
}

NodeLayout parse_layout(const std::string& text) {
    for (NodeLayout layout : {NodeLayout::Sequential, NodeLayout::Scattered}) {
        if (text == to_string(layout)) {
            return layout;
        }
    }
    throw std::invalid_argument("未知的節點配置：" + text);
}

DuplicateMode parse_duplicate_mode(const std::string& text) {
    if (text == "uniform") return DuplicateMode::Uniform;
    if (text == "zipf") return DuplicateMode::Zipf;
    throw std::invalid_argument("未知的重複模式：" + text);
}

CoreType parse_core(const std::string& text) {
    if (text == "performance") return CoreType::Performance;
    if (text == "efficiency") return CoreType::Efficiency;
    throw std::invalid_argument("未知的核心種類：" + text);
}

// stream.eof() 確認文字全部讀完，因此 0.1x 之類的內容會被拒絕。
double parse_ratio(const std::string& text) {
    std::istringstream stream(text);
    double value = 0.0;
    if (!(stream >> value) || !stream.eof() || !(value >= 0.0 && value <= 1.0)) {
        throw std::invalid_argument("比例必須介於 0 與 1：" + text);
    }
    return value;
}

// 名稱必須存在於登錄表，拼錯時立即提示，而不是悄悄略過。
std::vector<std::string> parse_structures(const std::string& text) {
    const std::vector<std::string> names = split(text, ',');
    const std::vector<CaseInfo> known = make_all_cases({});
    for (const std::string& name : names) {
        if (std::none_of(known.begin(), known.end(),
                         [&](const CaseInfo& info) { return info.structure == name; })) {
            throw std::invalid_argument("未知的演算法：" + name);
        }
    }
    return names;
}

// 去除重複項並保留原順序；重複的 size 或 seed 會讓平均值重複計算。
template <typename T>
std::vector<T> unique_values(const std::vector<T>& values) {
    std::vector<T> result;
    for (const T& value : values) {
        if (std::find(result.begin(), result.end(), value) == result.end()) {
            result.push_back(value);
        }
    }
    return result;
}

// 切開清單，以 parser 逐項轉換，再去除重複。
template <typename Parser>
auto parse_list(const std::string& text, Parser parser) {
    std::vector<decltype(parser(text))> values;
    for (const std::string& part : split(text, ',')) {
        values.push_back(parser(part));
    }
    return unique_values(values);
}

// 預設的測試範圍：2 萬到 10 萬筆，每 1 萬一級，共 9 級，搭配 5 個種子與 3 種分布。
Options default_options() {
    Options options;
    for (std::size_t size = 20000; size <= 100000; size += 10000) {
        options.runner.sizes.push_back(size);
    }
    options.runner.seeds = {42, 100, 777, 2026, 99999};
    options.runner.distributions = {Distribution::Random, Distribution::NearlySorted,
                                    Distribution::HighlyDuplicate};
    return options;
}

// 將一組「名稱 數值」寫入設定。
void apply_option(Options& options, const std::string& name, const std::string& value) {
    RunnerConfig& runner = options.runner;
    if (name == "--sizes") {
        runner.sizes = parse_list(value, parse_size);
    } else if (name == "--seeds") {
        runner.seeds = parse_list(value, parse_integer);
    } else if (name == "--dist") {
        runner.distributions = parse_list(value, parse_distribution);
    } else if (name == "--algo") {
        runner.structures = parse_structures(value);
    } else if (name == "--iterations") {
        runner.iterations = parse_positive(value);
    } else if (name == "--warmup") {
        runner.warmup = static_cast<std::size_t>(parse_integer(value));
    } else if (name == "--queries") {
        runner.index_queries = parse_positive(value);
    } else if (name == "--linear-queries") {
        runner.linear_queries = parse_positive(value);
    } else if (name == "--energy-seconds") {
        runner.energy_seconds = parse_positive(value);
        runner.measure_energy = true;
    } else if (name == "--perturb") {
        runner.generator.perturbation = parse_ratio(value);
    } else if (name == "--dup-mode") {
        runner.generator.duplicate_mode = parse_duplicate_mode(value);
    } else if (name == "--pivot") {
        runner.cases.pivot = parse_pivot(value);
    } else if (name == "--node-layout") {
        runner.cases.node_layout = parse_layout(value);
    } else if (name == "--core") {
        options.core = parse_core(value);
    } else if (name == "--output") {
        options.output = std::filesystem::path(value);
    } else {
        throw std::invalid_argument("未知的參數：" + name);
    }
}

}  // namespace

// argv[0] 是程式名稱，因此由 1 開始。--no-pin 與 --energy 不需要數值，單獨處理。
Options parse_options(int argc, const char* const* argv) {
    Options options = default_options();
    for (int i = 1; i < argc; ++i) {
        const std::string name = argv[i];
        if (name == "--help" || name == "-h") {
            options.show_help = true;
            return options;
        }
        if (name == "--no-pin") {
            options.pin_core = false;
            continue;
        }
        if (name == "--energy") {
            options.runner.measure_energy = true;
            continue;
        }
        if (i + 1 >= argc) {
            throw std::invalid_argument("未知的參數或缺少數值：" + name);
        }
        const std::string value = argv[++i];
        try {
            apply_option(options, name, value);
        } catch (const std::invalid_argument& error) {
            // 在錯誤訊息前加上參數名稱，使用者才知道是哪一個參數有問題。
            throw std::invalid_argument(name + "：" + error.what());
        }
    }
    return options;
}

std::string help_text() {
    return R"(用法：benchmark [選項]

測試範圍
  --sizes 20000,50000      資料量清單（預設 20000 至 100000，每 10000 一級）
  --seeds 42,100           隨機種子（預設 42,100,777,2026,99999）
  --dist LIST              random,nearly_sorted,highly_duplicate（預設全部）
  --algo LIST              Array,LinkedList,UnrolledLinkedList,HashTable,
                           RedBlackTree,BinarySearch,QuickSort,MergeSort（預設以上全部）
                           改良版：BranchlessSearch,EytzingerSearch
                           標準函式庫：StdSort,StdStableSort,StdLowerBound,StdMap,
                           StdMapPool,StdUnorderedMap,StdUnorderedMapPool

計時
  --iterations N           每個種子的計時次數（預設 10）
  --warmup N               計時前的暖機次數（預設 2）
  --queries N              搜尋結構的查詢次數（預設 100000）
  --linear-queries N       線性結構的查詢次數（預設 32）
  --core TYPE              固定的核心：performance（P-Core）或 efficiency（E-Core）
                           （預設 performance）
  --no-pin                 不固定核心、不提高優先權

能量（整顆 CPU 的 RAPL Package 讀數）
  --energy                 計時後另外量測每次操作的能量，耗時較長
  --energy-seconds N       每個操作為此重複執行的秒數（預設 2，並啟用 --energy）

資料與演算法變因
  --perturb R              近乎已排序資料的擾動比例（預設 0.01）
  --dup-mode MODE          uniform 或 zipf（預設 uniform）
  --pivot P                快速排序：first、middle 或 median3（預設 first）
  --node-layout L          節點記憶體配置：sequential 或 scattered（預設 sequential）

輸出
  --output PATH            CSV 路徑（預設 results/benchmark_results.csv）
                           彙整結果另存為同目錄的 *_summary.csv
  --help                   顯示此說明
)";
}
