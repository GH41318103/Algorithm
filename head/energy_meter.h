#pragma once

#include <cstddef>
#include <memory>

// 透過 Windows「Energy Meter」效能計數器讀取 CPU 封裝（RAPL Package 0）的累計能量。
// 數值涵蓋整顆 CPU，包含背景程式與內顯，無法區分個別程序。
class EnergyMeter {
public:
    // 系統不提供此計數器時丟出 std::runtime_error。
    EnergyMeter();
    ~EnergyMeter();

    EnergyMeter(const EnergyMeter&) = delete;
    EnergyMeter& operator=(const EnergyMeter&) = delete;

    // 累計能量（焦耳），只有兩次讀數的差值有意義。
    double package_joules();

    // 讓目前執行緒休眠一段時間，回傳期間的平均功率（瓦）。
    double measure_idle_watts(double seconds);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// 單次操作的能量。
struct EnergyResult {
    double net_joules;      // 扣除閒置功耗；操作太輕或背景干擾大時可能為負值
    double package_joules;  // 未扣除閒置功耗
    double idle_watts;      // 扣除時採用的閒置功率
};

// 由一段重複執行期間的總能量推算單次操作的能量。
// elapsed_seconds 為整段時間；run_seconds 只含操作本身，不含還原輸入等準備工作。
// 準備工作的能量依時間比例排除，等同假設兩者功率相同。
EnergyResult energy_per_operation(double joules, double elapsed_seconds, double run_seconds,
                                  std::size_t repetitions, double idle_watts);
