#pragma once

#include <string>

// 以 RAII 標記一個 VTune ITT 工作區段，可巢狀使用。
// 未以 BENCHMARK_WITH_VTUNE_ITT 編譯時為空操作；標記本身不會啟動收集。
class VtuneTask {
public:
    explicit VtuneTask(const std::string& name);
    ~VtuneTask();

    VtuneTask(const VtuneTask&) = delete;
    VtuneTask& operator=(const VtuneTask&) = delete;

    static bool enabled();
};
