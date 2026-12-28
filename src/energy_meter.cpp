// 能量量測的實作。運作原理見 energy_meter.h。
#include "energy_meter.h"

#include <stdexcept>

// 先求整段期間的平均功率，再乘以單次操作的時間：
//   單次能量     = 平均功率 x 單次時間
//   單次淨能量   = （平均功率 - 閒置功率）x 單次時間
// 例：2 秒共 20 J，平均 10 W；操作本身占 1 秒、共 10 次，每次 0.1 秒，因此每次 1 J。
EnergyResult energy_per_operation(double joules, double elapsed_seconds, double run_seconds,
                                  std::size_t repetitions, double idle_watts) {
    if (elapsed_seconds <= 0.0 || repetitions == 0) {
        throw std::invalid_argument("energy_per_operation: 沒有有效的量測區間");
    }
    const double watts = joules / elapsed_seconds;
    const double seconds_per_run = run_seconds / static_cast<double>(repetitions);
    return {(watts - idle_watts) * seconds_per_run, watts * seconds_per_run, idle_watts};
}

#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <pdh.h>
#include <pdhmsg.h>

#include "platform.h"

namespace {
// 1 pWh = 1e-12 瓦時 = 1e-12 x 3600 焦耳 = 3.6e-9 焦耳。
constexpr double kJoulesPerUnit = 3.6e-9;  // 計數器單位為皮瓦時（pWh）
}

// Windows 的型別藏在 Impl 中，標頭檔因此不需要引入 windows.h。
struct EnergyMeter::Impl {
    PDH_HQUERY query = nullptr;
    PDH_HCOUNTER counter = nullptr;

    ~Impl() {
        if (query != nullptr) {
            PdhCloseQuery(query);
        }
    }
};

EnergyMeter::EnergyMeter() : impl_(std::make_unique<Impl>()) {
    // 使用英文計數器名稱，不受 Windows 顯示語言影響
    if (PdhOpenQueryW(nullptr, 0, &impl_->query) != ERROR_SUCCESS ||
        PdhAddEnglishCounterW(impl_->query, L"\\Energy Meter(RAPL_Package0_PKG)\\Energy", 0,
                              &impl_->counter) != ERROR_SUCCESS) {
        throw std::runtime_error("此系統不提供 Energy Meter 的 RAPL_Package0_PKG 計數器，"
                                 "無法使用 --energy");
    }
    if (package_joules() <= 0.0) {
        throw std::runtime_error("Energy Meter 的讀數為 0，無法使用 --energy");
    }
}

EnergyMeter::~EnergyMeter() = default;

// 讀取累計值並換算為焦耳。
double EnergyMeter::package_joules() {
    PDH_RAW_COUNTER raw{};
    if (PdhCollectQueryData(impl_->query) != ERROR_SUCCESS ||
        PdhGetRawCounterValue(impl_->counter, nullptr, &raw) != ERROR_SUCCESS ||
        (raw.CStatus != PDH_CSTATUS_VALID_DATA && raw.CStatus != PDH_CSTATUS_NEW_DATA)) {
        throw std::runtime_error("讀取 Energy Meter 失敗");
    }
    return static_cast<double>(raw.FirstValue) * kJoulesPerUnit;
}

// 休眠期間 CPU 沒有執行測試，消耗的能量除以時間就是閒置功率。
double EnergyMeter::measure_idle_watts(double seconds) {
    const double start_joules = package_joules();
    const double start_ms = now_ms();
    Sleep(static_cast<DWORD>(seconds * 1000.0));
    const double joules = package_joules() - start_joules;
    return joules / ((now_ms() - start_ms) / 1000.0);
}

#else

struct EnergyMeter::Impl {};
EnergyMeter::EnergyMeter() { throw std::runtime_error("此平台不支援 --energy"); }
EnergyMeter::~EnergyMeter() = default;
double EnergyMeter::package_joules() { return 0.0; }
double EnergyMeter::measure_idle_watts(double) { return 0.0; }

#endif
