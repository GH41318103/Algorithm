// 記憶體池的實作。運作原理見 memory_pool.h。
#include "memory_pool.h"

#include <cstring>
#include <limits>
#include <new>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>

const char* to_string(NodeLayout layout) {
    return layout == NodeLayout::Sequential ? "sequential" : "scattered";
}

MemoryPool::MemoryPool(std::size_t slot_size, std::size_t slot_count, NodeLayout layout)
    : slot_size_(slot_size), slot_count_(slot_count) {
    if (slot_size == 0 || slot_count > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("MemoryPool: 不支援的槽位大小或數量");
    }

    if (layout == NodeLayout::Scattered) {
        // Fisher-Yates 洗牌：由後往前，每個位置與前方（含自己）的隨機位置交換，
        // 每一種排列出現的機率相同。order_[i] 為第 i 次配置要交出的槽位編號。
        order_.resize(slot_count);
        std::iota(order_.begin(), order_.end(), 0u);
        std::mt19937_64 engine(42);  // 固定種子，確保每次執行的配置完全相同
        for (std::size_t i = slot_count; i > 1; --i) {
            std::uniform_int_distribution<std::size_t> pick(0, i - 1);
            std::swap(order_[i - 1], order_[pick(engine)]);
        }
    }

    // 寫入一次，讓作業系統現在就分配實體記憶體；否則第一次存取才分配，會混入計時。
    const std::size_t bytes = slot_size * slot_count;
    memory_ = static_cast<unsigned char*>(
        ::operator new(bytes, std::align_val_t{kAlignment}));
    std::memset(memory_, 0, bytes);  // 預先觸碰分頁
}

MemoryPool::~MemoryPool() {
    ::operator delete(memory_, std::align_val_t{kAlignment});
}

// 歸還：在槽位中寫入目前的串列開頭，再讓自己成為新的開頭。
// 以 memcpy 存取，是因為槽位原本存放的是其他型別的物件。
void MemoryPool::deallocate(void* slot) {
    if (slot_size_ < sizeof(void*)) {
        throw std::logic_error("MemoryPool: 槽位太小，無法個別歸還");
    }
    std::memcpy(slot, &free_list_, sizeof(void*));
    free_list_ = slot;
    ++freed_;
}

// 配置：優先取用歸還過的槽位，沒有時才取下一個從未用過的槽位。
void* MemoryPool::allocate() {
    if (free_list_ != nullptr) {
        void* slot = free_list_;
        std::memcpy(&free_list_, slot, sizeof(void*));
        --freed_;
        return slot;
    }
    if (used_ == slot_count_) {
        throw std::bad_alloc();
    }
    // order_ 為空代表 Sequential，直接依序使用。
    const std::size_t slot = order_.empty() ? used_ : order_[used_];
    ++used_;
    return memory_ + slot * slot_size_;
}
