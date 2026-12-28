// 自動選擇的實作。運作原理見 algorithm_selector.h。
#include "algorithm_selector.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <stdexcept>

#include "merge_sort.h"
#include "quick_sort.h"

namespace {

// 抽樣的位置數。越多越準，但成本越高；此數量的成本約為數十微秒。
constexpr std::size_t kSamples = 512;
constexpr double kMinimumDisorder = 1e-4;  // 對數內插的下限
const char* const kHeader = "structure,operation,few_distinct,disorder,size,milliseconds,watts";

// 線性內插；slope 端點外由呼叫端決定要夾住或外插。
double interpolate(double x, double x0, double x1, double y0, double y1) {
    return x1 == x0 ? y0 : y0 + (y1 - y0) * (x - x0) / (x1 - x0);
}

// 找出包圍 value 的兩個相鄰刻度；超出範圍時回傳最靠近端點的一對。
std::pair<double, double> bracket(const std::set<double>& ticks, double value) {
    auto upper = ticks.lower_bound(value);
    if (upper == ticks.end()) {
        --upper;
    }
    if (upper == ticks.begin()) {
        if (ticks.size() > 1) {
            ++upper;
        } else {
            return {*upper, *upper};
        }
    }
    return {*std::prev(upper), *upper};
}

}  // namespace

// 觀察資料特徵，只讀取約 512 處，每處連續三個元素。
DataProfile profile_data(const std::int64_t* data, std::size_t size) {
    DataProfile profile;
    profile.size = size;
    if (size < 3) {
        return profile;
    }

    // 將資料等分後在每段內取一個擬隨機位置，避免固定間距剛好對上資料的週期。
    const std::size_t samples = std::min(kSamples, size - 2);
    std::vector<std::int64_t> values;
    values.reserve(samples);
    std::size_t valid = 0;
    std::size_t turns = 0;
    std::uint64_t state = 0x9e3779b97f4a7c15ULL;
    for (std::size_t i = 0; i < samples; ++i) {
        const std::size_t first = (size - 2) * i / samples;
        const std::size_t last = (size - 2) * (i + 1) / samples;
        // 線性同餘產生器：以乘法與加法產生擬隨機數，種子固定，因此結果可以重現。
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const std::size_t at = first + static_cast<std::size_t>(state >> 33) % (last - first);
        const std::int64_t a = data[at];
        const std::int64_t b = data[at + 1];
        const std::int64_t c = data[at + 2];
        values.push_back(b);
        // 有相等的元素時無法判斷升降，不列入計算。
        if (a != b && b != c) {
            ++valid;
            // 前後兩段的升降方向不同，就是一次轉折。
            turns += (a < b) != (b < c) ? 1 : 0;
        }
    }

    // 相鄰三個元素中間為峰或谷即為「轉折」。遞增、遞減都沒有轉折，隨機資料的機率為 2/3。
    // 若有 p 比例的元素錯位，轉折機率 t = 2/3 * (1 - (1 - p)^3)，由此反推 p。
    if (valid > 0) {
        const double rate = static_cast<double>(turns) / static_cast<double>(valid);
        profile.disorder = 1.0 - std::cbrt(std::max(0.0, 1.0 - 1.5 * rate));
    }

    // 相異值的比例：將樣本排序後去除相鄰的重複值，剩下的個數即為相異值的數量。
    std::sort(values.begin(), values.end());
    const auto distinct = std::unique(values.begin(), values.end()) - values.begin();
    profile.distinct_ratio = static_cast<double>(distinct) / static_cast<double>(samples);
    return profile;
}

// 建構時檢查校準資料是否完整：每種操作都要有正確的數值，且格點不可缺漏或重複。
// 先在這裡擋下錯誤，估計時就不必處理缺少資料的情況。
CostModel::CostModel(std::vector<CalibrationPoint> points) : points_(std::move(points)) {
    const std::vector<std::pair<std::string, std::string>> required = {
        {"QuickSort", "sort"},      {"MergeSort", "sort"},      {"HashTable", "build"},
        {"HashTable", "search"},    {"RedBlackTree", "build"},  {"RedBlackTree", "search"},
        {"BinarySearch", "build"},  {"BinarySearch", "search"}};
    for (const auto& item : required) {
        for (bool few : {false, true}) {
            std::set<std::pair<double, std::size_t>> cells;
            std::set<double> disorders;
            std::set<std::size_t> sizes;
            std::size_t count = 0;
            for (const CalibrationPoint& p : points_) {
                if (p.structure != item.first || p.operation != item.second ||
                    p.few_distinct != few) {
                    continue;
                }
                if (!(p.milliseconds > 0.0) || !(p.watts >= 0.0) || p.size == 0 ||
                    !(p.disorder > 0.0 && p.disorder <= 1.0)) {
                    throw std::invalid_argument("校準資料的數值無效：" + p.structure);
                }
                ++count;
                cells.emplace(p.disorder, p.size);
                disorders.insert(p.disorder);
                sizes.insert(p.size);
            }
            // 格點數 = 錯位比例的級數 x 資料量的級數，且沒有重複，才是完整的格點。
            if (count == 0 || cells.size() != count || count != disorders.size() * sizes.size()) {
                throw std::invalid_argument("校準資料不完整或重複：" + item.first + "/" +
                                            item.second);
            }
        }
    }
}

// 讀取校準檔。欄位名稱或數值不符時立即停止，避免以錯誤的成本做選擇。
CostModel CostModel::load(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("無法讀取校準檔 " + path.string() +
                                 "，請先執行 auto_select calibrate");
    }
    std::string line;
    std::getline(file, line);
    // 在 Windows 編輯過的檔案，行尾可能多一個 \r。
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    if (line != kHeader) {
        throw std::invalid_argument("校準檔的欄位不符：" + path.string());
    }
    std::vector<CalibrationPoint> points;
    while (std::getline(file, line)) {
        if (line.empty() || line == "\r") {
            continue;
        }
        // 將逗號換成空白，就能用 >> 依序讀出各欄位。
        std::replace(line.begin(), line.end(), ',', ' ');
        std::istringstream fields(line);
        CalibrationPoint p;
        if (!(fields >> p.structure >> p.operation >> p.few_distinct >> p.disorder >> p.size >>
              p.milliseconds >> p.watts)) {
            throw std::invalid_argument("校準檔格式錯誤：" + line);
        }
        points.push_back(p);
    }
    return CostModel(std::move(points));
}

// 寫出校準檔，格式與 load() 相同。
void CostModel::save(const std::filesystem::path& path) const {
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
    std::ofstream file(path);
    file << kHeader << '\n' << std::setprecision(9);
    for (const CalibrationPoint& p : points_) {
        file << p.structure << ',' << p.operation << ',' << p.few_distinct << ',' << p.disorder
             << ',' << p.size << ',' << p.milliseconds << ',' << p.watts << '\n';
    }
    file.close();
    if (!file) {
        throw std::runtime_error("無法寫入 " + path.string());
    }
}

// 雙線性內插：在「錯位比例 x 資料量」的格點上，找出包圍目標的四個校準點。
// 先沿資料量方向內插兩次，再沿錯位比例方向內插一次，全程使用對數。
double CostModel::estimate(const std::string& structure, const std::string& operation,
                           const DataProfile& profile, Objective objective) const {
    // 少數幾種值但排列有序時，排序成本取決於順序而非重複，因此改用有序的校準點。
    const bool few =
        profile.few_distinct() && (operation != "sort" || profile.disorder > 0.5);
    std::vector<const CalibrationPoint*> rows;
    std::set<double> disorders;
    std::set<double> sizes;
    for (const CalibrationPoint& p : points_) {
        if (p.structure == structure && p.operation == operation && p.few_distinct == few) {
            rows.push_back(&p);
            disorders.insert(p.disorder);
            sizes.insert(static_cast<double>(p.size));
        }
    }
    if (rows.empty()) {
        throw std::invalid_argument("沒有校準資料：" + structure + "/" + operation);
    }

    // 取得一個格點的成本對數；以能量為目標時，成本為毫秒 x 瓦 = 毫焦耳。
    const auto log_cost = [&](double disorder, double size) {
        for (const CalibrationPoint* p : rows) {
            if (p->disorder == disorder && static_cast<double>(p->size) == size) {
                if (objective == Objective::Energy && p->watts == 0.0) {
                    throw std::invalid_argument("校準檔沒有功率資料，請以 --energy 重新校準");
                }
                return std::log(p->milliseconds * (objective == Objective::Energy ? p->watts : 1.0));
            }
        }
        throw std::logic_error("校準格點不完整");
    };

    // 錯位比例夾在校準範圍內；資料量則允許外插。
    const double disorder = std::clamp(std::max(profile.disorder, kMinimumDisorder),
                                       *disorders.begin(), *disorders.rbegin());
    const double size = static_cast<double>(std::max<std::size_t>(profile.size, 1));
    const auto [d0, d1] = bracket(disorders, disorder);
    const auto [n0, n1] = bracket(sizes, size);
    const auto at_size = [&, n0 = n0, n1 = n1](double d) {
        return interpolate(std::log(size), std::log(n0), std::log(n1), log_cost(d, n0),
                           log_cost(d, n1));
    };
    // 內插的結果是對數，取指數還原為原本的單位。
    return std::exp(
        interpolate(std::log(disorder), std::log(d0), std::log(d1), at_size(d0), at_size(d1)));
}

// 比較兩種排序的估計成本，取較低者。
Choice CostModel::choose_sort(const DataProfile& profile, Objective objective) const {
    const double quick = estimate("QuickSort", "sort", profile, objective);
    const double merge = estimate("MergeSort", "sort", profile, objective);
    return quick < merge ? Choice{"QuickSort", quick} : Choice{"MergeSort", merge};
}

// 比較三種索引的總成本：建立一次，再加上所有查詢。
Choice CostModel::choose_index(const DataProfile& profile, double expected_queries,
                               Objective objective) const {
    if (!(expected_queries >= 0.0)) {
        throw std::invalid_argument("預期查詢次數不可為負");
    }
    Choice best{"", 0.0};
    for (const char* structure : {"HashTable", "RedBlackTree", "BinarySearch"}) {
        const double cost =
            estimate(structure, "build", profile, objective) +
            expected_queries * estimate(structure, "search", profile, objective);
        if (best.structure.empty() || cost < best.estimated_cost) {
            best = {structure, cost};
        }
    }
    return best;
}

// 觀察、選擇、執行排序。只有選到合併排序時，才配置它需要的暫存空間。
std::string auto_sort(std::vector<std::int64_t>& data, const CostModel& model,
                      Objective objective) {
    const Choice choice = model.choose_sort(profile_data(data.data(), data.size()), objective);
    if (choice.structure == "QuickSort") {
        quick_sort(data.data(), data.size());
    } else {
        std::vector<std::int64_t> buffer(data.size());
        merge_sort(data.data(), buffer.data(), data.size());
    }
    return choice.structure;
}

AutoIndex::AutoIndex(const std::vector<std::int64_t>& values, double expected_queries,
                     const CostModel& model, Objective objective)
    : structure_(model.choose_index(profile_data(values.data(), values.size()), expected_queries,
                                    objective)
                     .structure) {
    // 雜湊表與紅黑樹都是逐筆插入，因此共用同一段程式；排序陣列則是一次建立。
    const auto fill = [&](auto index) {
        for (std::int64_t value : values) {
            index->insert(value);
        }
        index_ = std::move(index);
    };
    if (structure_ == "HashTable") {
        fill(std::make_unique<HashTable>(values.size()));
    } else if (structure_ == "RedBlackTree") {
        fill(std::make_unique<RedBlackTree>(values.size()));
    } else {
        auto array = std::make_unique<SortedArray>(values.size());
        array->build(values);
        index_ = std::move(array);
    }
}

// std::visit 依 variant 目前存放的型別，呼叫對應結構的 contains()。
bool AutoIndex::contains(std::int64_t key) const {
    return std::visit([&](const auto& index) { return index->contains(key); }, index_);
}
