#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// 節點在記憶體池中的配置順序。
enum class NodeLayout {
    Sequential,  // 依配置先後連續擺放（剛建立、未碎片化的理想狀態）
    Scattered    // 以固定種子打散槽位（模擬長期增刪後的碎片化堆積）
};

const char* to_string(NodeLayout layout);

// 固定槽位大小的記憶體池。
// 建構時一次配置並觸碰所有分頁，之後 allocate() 不再呼叫作業系統，
// 因此計時區段量到的是資料結構本身，而不是記憶體配置器或 page fault。
class MemoryPool {
public:
    static constexpr std::size_t kAlignment = 64;  // 對齊 cache line

    MemoryPool(std::size_t slot_size, std::size_t slot_count,
               NodeLayout layout = NodeLayout::Sequential);
    ~MemoryPool();

    MemoryPool(const MemoryPool&) = delete;
    MemoryPool& operator=(const MemoryPool&) = delete;

    // 取得一個未初始化的槽位；用盡時丟出 std::bad_alloc。
    void* allocate();

    // 一次歸還所有槽位（O(1)）。只適用於不需解構的節點型別。
    void reset() { used_ = 0; }

    std::size_t used_slots() const { return used_; }
    std::size_t used_bytes() const { return used_ * slot_size_; }

private:
    std::size_t slot_size_;
    std::size_t slot_count_;
    std::size_t used_ = 0;
    unsigned char* memory_ = nullptr;
    std::vector<std::uint32_t> order_;  // 只有 Scattered 使用
};
