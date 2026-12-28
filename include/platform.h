#pragma once

#include <string>

// 與作業系統相關的功能集中於此，其他檔案不需要區分平台。
//
// 將主控台輸出設為 UTF-8，避免中文亂碼。
void enable_utf8_console();

// 單調遞增的高解析度時間（毫秒），只有兩次呼叫的差值有意義。
// Windows 直接使用 QueryPerformanceCounter：部分 MinGW 版本的
// std::chrono::steady_clock 解析度只有 1 微秒，不足以量測短操作。
double now_ms();

// 混合架構 CPU 的核心種類。
enum class CoreType {
    Performance,  // P-Core：速度快、功率高
    Efficiency    // E-Core：速度較慢、功率較低
};

// 將目前執行緒固定在一顆核心並提高優先權，以降低排程雜訊。
// 混合架構的 CPU 有快慢兩種核心，若執行途中被換到另一種核心，計時結果就無法比較。
// 回傳給使用者看的結果說明。指定 Efficiency 但 CPU 沒有 E-Core 或固定失敗時，
// 丟出 std::runtime_error，避免以其他核心的結果冒充。
std::string pin_to_core(CoreType type = CoreType::Performance);
