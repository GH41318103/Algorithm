#pragma once

#include <string>

// 以 RAII 標記一個 VTune ITT 工作區段，可巢狀使用。
// 未以 BENCHMARK_WITH_VTUNE_ITT 編譯時為空操作；標記本身不會啟動收集。
//
// 運作原理
//   VTune 分析的是整個程式，包含產生資料等不需要觀察的部分。
//   在程式中標記區段的開始與結束，VTune 就能分別列出每一種操作的指標。
//   建構時開始、解構時結束，因此離開大括號就會自動結束，發生例外時也不會遺漏。
class VtuneTask {
public:
    explicit VtuneTask(const std::string& name);
    ~VtuneTask();

    VtuneTask(const VtuneTask&) = delete;
    VtuneTask& operator=(const VtuneTask&) = delete;

    static bool enabled();
};
