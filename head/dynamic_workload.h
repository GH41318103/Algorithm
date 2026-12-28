#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// 動態工作負載：資料結構建好之後，仍持續查詢、更新與讀取範圍。
//
// 運作原理
//   實際應用的資料經常變動，因此只比較「建立一次、之後只查詢」並不足夠。
//   這裡依指定的比例產生一連串操作，讓每種結構執行完全相同的內容，再比較平均時間。
//
//   三種結構各有弱點，因此比例不同，最適合的結構也不同：
//
//     結構        單鍵查詢    插入與刪除    範圍查詢
//     雜湊表      O(1)        O(1)          O(N)，必須掃描全部
//     紅黑樹      O(log N)    O(log N)      O(log N + 範圍內的筆數)
//     排序陣列    O(log N)    O(N)，搬移    O(log N + 範圍內的筆數)
//
//   自動選擇：先分別量測三種操作的單價，再依比例加權，估計混合後的平均成本。

// 各種操作的比例，總和為 1；產生的操作次數會精確符合（四捨五入到整數）。
// 更新由插入與刪除交替組成，因此資料量維持不變。
struct OperationMix {
    double lookup;
    double update;
    double range;
};

// 一次操作。
struct WorkloadOperation {
    enum class Kind : std::uint8_t { Lookup, Insert, Erase, Range };
    Kind kind;
    std::int64_t key;   // Range 的下界
    std::int64_t high;  // 只有 Range 使用
};

struct DynamicWorkload {
    std::vector<std::int64_t> initial;          // 開始前已存在的資料
    std::vector<WorkloadOperation> warmup;      // 不計時；只含查詢與更新，讓快取進入穩定狀態
    std::vector<WorkloadOperation> operations;  // 計時的操作
    std::size_t insert_count = 0;               // 兩段合計的插入次數，用來預留空間
};

constexpr std::size_t kRangeKeys = 100;  // 每次範圍查詢平均涵蓋的鍵數

// 鍵均勻分布於整個 64 位元整數範圍。查詢鍵一半存在、一半幾乎必定不存在。
DynamicWorkload generate_workload(std::size_t size, std::uint64_t seed, OperationMix mix,
                                  std::size_t operation_count);

// 支援動態操作的結構：HashTable、RedBlackTree、SortedArray 與對照組 StdUnorderedMap、StdMap。
const std::vector<std::string>& dynamic_structures();

struct DynamicResult {
    double ns_per_operation;  // 各次的截尾中位數
    std::uint64_t digest;     // 所有操作結果的摘要，各結構必須相同
};

// 每次都重新建立並暖機後才計時。單次超過 1 秒時最多執行 3 次，超過 5 秒則只執行 1 次。
DynamicResult measure_dynamic(const std::string& structure, const DynamicWorkload& workload,
                              std::size_t iterations);

// ---- 自動選擇 ----

struct DynamicCostPoint {
    std::string structure;
    std::string operation;  // lookup、update 或 range
    std::size_t size;
    double nanoseconds;
};

// 依各操作的校準成本，估計混合工作負載的平均成本並選出最低者。
class DynamicCostModel {
public:
    // 每種結構與操作都必須有相同的資料量，且至少兩級；否則丟出 std::invalid_argument。
    explicit DynamicCostModel(std::vector<DynamicCostPoint> points);

    static DynamicCostModel load(const std::filesystem::path& path);
    void save(const std::filesystem::path& path) const;

    // 每次操作的平均奈秒數。資料量在校準範圍外時沿用最近一段的趨勢。
    double estimate(const std::string& structure, std::size_t size, OperationMix mix) const;
    std::string choose(std::size_t size, OperationMix mix) const;

    static const std::vector<std::string>& candidates();

private:
    std::vector<DynamicCostPoint> points_;
};
