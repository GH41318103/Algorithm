#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "data_generator.h"
#include "memory_pool.h"
#include "quick_sort.h"

// 測試執行器與各演算法之間的共同介面。
//
// 運作原理
//   執行器只認得這個介面，不需要知道測的是哪一種演算法。每次計時的流程為：
//
//     before_run()   準備，例如還原未排序的資料（不計時）
//     run()          執行演算法（計時）
//     result()       取得結果，與同類別的其他演算法比對（不計時）
//
//   計時與正確性檢查因此只寫一次，所有演算法的測試條件也必定相同。
class BenchmarkCase {
public:
    virtual ~BenchmarkCase() = default;

    // 可量測的操作，依執行順序排列（例如先 build 再 search）。
    virtual std::vector<std::string> operations() const = 0;

    // 每次計時前的準備工作，不計時。
    virtual void before_run(const std::string& operation) = 0;

    // 該操作是否為唯讀，可不經 before_run() 連續重複執行。
    // 執行器會將極短的唯讀操作批次重複，避免受限於計時器解析度。
    virtual bool is_read_only(const std::string& operation) const {
        return operation == "traverse" || operation == "search";
    }

    // 被計時的工作。
    virtual void run(const std::string& operation) = 0;

    // 最近一次 run() 的結果摘要，不計時。
    // 同類別的所有演算法對同一輸入必須得到相同值，執行器以此驗證正確性。
    virtual std::uint64_t result() const = 0;

    // 資料結構本身（排序則為資料加輔助空間）佔用的位元組數。
    virtual std::size_t memory_bytes() const = 0;
};

// 由命令列指定、會影響演算法行為的設定。
struct CaseConfig {
    NodeLayout node_layout = NodeLayout::Sequential;
    PivotStrategy pivot = PivotStrategy::First;
};

// 登錄表的一筆資料：演算法的名稱，以及如何建立它的測試。
struct CaseInfo {
    std::string category;   // Linear / Search / Sort
    std::string structure;  // Array、LinkedList...
    std::string variant;    // 影響結果的設定，例如 pivot=first；無則為空字串
    // dataset 必須比建立出來的 case 活得更久。
    std::function<std::unique_ptr<BenchmarkCase>(const Dataset&)> create;
    // 對照組與改良版：只在 --algo 指定時執行，不影響 8 種演算法的預設評測。
    bool optional = false;
};

// 8 種演算法與對照組的登錄表。新增演算法時只需在 benchmark_case.cpp 加入一筆。
std::vector<CaseInfo> make_all_cases(const CaseConfig& config);
