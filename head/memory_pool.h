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
//
// 運作原理
//   把一大塊記憶體切成大小相同的槽位，每個槽位存放一個節點。
//
//     memory_  [ 槽 0 ][ 槽 1 ][ 槽 2 ][ 槽 3 ] ...
//
//   Sequential：依序交出槽 0、1、2...，連續建立的節點在記憶體中相鄰。
//   Scattered： 依打亂後的順序交出，例如槽 7、2、9...，連續建立的節點散落各處。
//   兩種模式的節點數與記憶體總量相同，唯一的差別是位置，因此能單獨量測「位置」的影響。
//
//   歸還的槽位以串列串接：用槽位本身存放「下一個空槽位」的位址，不需要額外的記憶體。
//
//     free_list_ -> [ 空槽 5 ] -> [ 空槽 2 ] -> nullptr
//
// 複雜度：allocate、deallocate、reset 皆為 O(1)。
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

    // 歸還單一槽位，之後的 allocate() 會優先重複使用。槽位至少要能容納一個指標。
    void deallocate(void* slot);

    // 一次歸還所有槽位（O(1)）。只適用於不需解構的節點型別。
    void reset() {
        used_ = 0;
        freed_ = 0;
        free_list_ = nullptr;
    }

    std::size_t used_slots() const { return used_ - freed_; }
    std::size_t used_bytes() const { return used_slots() * slot_size_; }

private:
    std::size_t slot_size_;
    std::size_t slot_count_;
    std::size_t used_ = 0;       // 曾經配置過的槽位數
    std::size_t freed_ = 0;      // 其中已歸還、等待重複使用的數量
    void* free_list_ = nullptr;  // 已歸還的槽位，以槽位內的指標串接
    unsigned char* memory_ = nullptr;
    std::vector<std::uint32_t> order_;  // 只有 Scattered 使用
};
