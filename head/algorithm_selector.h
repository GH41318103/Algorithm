#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <variant>
#include <vector>

#include "binary_search.h"
#include "hash_table.h"
#include "red_black_tree.h"

// 自動選擇演算法：抽樣估計資料特徵，再以校準過的成本模型選出預期成本最低者。
//
// 運作原理
//   沒有一種演算法在所有情況下都最快，因此分三步決定：
//
//     1. 觀察：只看資料中約 512 個位置，估計「有多亂」與「重複多不多」。
//     2. 估計：查詢事先在這台電腦上量測的成本表，推算每種演算法處理這筆資料的成本。
//     3. 選擇：採用估計成本最低的一種。
//
//   成本表的格點為「錯位比例 x 資料量」，格點之間以內插推算。
//   排序與建立索引的時間大致與資料量的某個次方成正比，取對數後接近直線，
//   因此在對數座標上做線性內插，比直接內插準確。
//
//   索引的總成本 = 建立成本 + 查詢次數 x 單次查詢成本
//     查詢少時，建立便宜的排序陣列較划算；查詢多時，查詢快的雜湊表較划算。
//
//   以能量為目標時，成本改為時間 x 功率。
//
// 複雜度：觀察與選擇的成本固定，不隨資料量增加，因此資料量大時可以忽略。

// 由抽樣估計的資料特徵。
struct DataProfile {
    std::size_t size = 0;
    double disorder = 0.0;        // 錯位元素的估計比例：0 為已排序（含反向），1 為完全隨機
    double distinct_ratio = 1.0;  // 樣本中相異值的比例

    bool few_distinct() const { return distinct_ratio < 0.5; }
};

// 只檢查固定數量的位置，成本與資料量無關。相同輸入必定得到相同結果。
DataProfile profile_data(const std::int64_t* data, std::size_t size);

// 最佳化目標：時間最短或能量最低。
enum class Objective { Time, Energy };

// 校準資料的一列：某種輸入下，單次操作的成本。search 為單次查詢，其餘為整個操作。
struct CalibrationPoint {
    std::string structure;
    std::string operation;
    bool few_distinct;
    double disorder;
    std::size_t size;
    double milliseconds;
    double watts;  // 執行該操作時的 CPU 封裝功率；未量測則為 0
};

// 選擇的結果。
struct Choice {
    std::string structure;
    double estimated_cost;  // Time 為毫秒，Energy 為毫焦耳
};

class CostModel {
public:
    // 同一操作的校準點必須構成完整的「錯位比例 x 資料量」格點，否則丟出 std::invalid_argument。
    explicit CostModel(std::vector<CalibrationPoint> points);

    static CostModel load(const std::filesystem::path& path);
    void save(const std::filesystem::path& path) const;

    // 估計單次操作的成本。在對數座標上內插；資料量超出校準範圍時沿用端點斜率外插。
    double estimate(const std::string& structure, const std::string& operation,
                    const DataProfile& profile, Objective objective) const;

    Choice choose_sort(const DataProfile& profile, Objective objective = Objective::Time) const;

    // expected_queries 為每次建立索引後預期的查詢次數。
    Choice choose_index(const DataProfile& profile, double expected_queries,
                        Objective objective = Objective::Time) const;

private:
    std::vector<CalibrationPoint> points_;
};

// 判斷特徵、選擇排序法並完成排序；回傳所選的演算法名稱。
std::string auto_sort(std::vector<std::int64_t>& data, const CostModel& model,
                      Objective objective = Objective::Time);

// 依資料特徵與預期查詢次數自動選擇結構的唯讀索引。
class AutoIndex {
public:
    AutoIndex(const std::vector<std::int64_t>& values, double expected_queries,
              const CostModel& model, Objective objective = Objective::Time);

    bool contains(std::int64_t key) const;
    const std::string& structure() const { return structure_; }

private:
    std::string structure_;
    // 三種索引只會存在一種，以 variant 存放，不需要共同的基底類別。
    std::variant<std::unique_ptr<HashTable>, std::unique_ptr<RedBlackTree>,
                 std::unique_ptr<SortedArray>>
        index_;
};
