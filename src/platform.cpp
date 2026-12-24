#include "platform.h"

#ifdef _WIN32

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstddef>
#include <vector>

namespace {

// EfficiencyClass 是 PROCESSOR_RELATIONSHIP 的第二個位元組（緊接在 Flags 之後）。
// 部分 MinGW 標頭仍將它併在 Reserved 中，因此依文件記載的位移讀取。
int efficiency_class(const PROCESSOR_RELATIONSHIP& processor) {
    return reinterpret_cast<const BYTE*>(&processor)[1];
}

}  // namespace

void enable_utf8_console() { SetConsoleOutputCP(CP_UTF8); }

double now_ms() {
    static const double ticks_per_ms = [] {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        return static_cast<double>(frequency.QuadPart) / 1000.0;
    }();
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return static_cast<double>(counter.QuadPart) / ticks_per_ms;
}

std::string pin_to_performance_core() {
    DWORD bytes = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &bytes);
    std::vector<std::byte> buffer(bytes);
    auto* info = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buffer.data());
    if (bytes == 0 || !GetLogicalProcessorInformationEx(RelationProcessorCore, info, &bytes)) {
        return "無法讀取 CPU 拓撲，未固定核心";
    }

    // EfficiencyClass 越大代表效能越高；同級時取最後一顆，避開常處理中斷的核心 0。
    int best_class = -1;
    GROUP_AFFINITY best{};
    for (DWORD offset = 0; offset < bytes;) {
        auto* item =
            reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buffer.data() + offset);
        if (efficiency_class(item->Processor) >= best_class) {
            best_class = efficiency_class(item->Processor);
            best = item->Processor.GroupMask[0];
        }
        offset += item->Size;
    }

    best.Mask &= ~best.Mask + 1;  // 只保留該核心的第一個邏輯處理器
    if (best.Mask == 0 || !SetThreadGroupAffinity(GetCurrentThread(), &best, nullptr)) {
        return "固定核心失敗，使用系統預設排程";
    }
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);

    int cpu = 0;
    while ((best.Mask >> cpu) != 1) {
        ++cpu;
    }
    return "已固定於邏輯處理器 " + std::to_string(cpu) + "（EfficiencyClass " +
           std::to_string(best_class) + "）並提高優先權";
}

#else

#include <chrono>

double now_ms() {
    return std::chrono::duration<double, std::milli>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

void enable_utf8_console() {}
std::string pin_to_performance_core() { return "此平台不支援固定核心"; }

#endif
