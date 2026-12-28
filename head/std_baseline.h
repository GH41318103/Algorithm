#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

#include "memory_pool.h"

// 標準函式庫對照組，用來檢驗自製實作的品質。不屬於 8 種演算法。
//
// 運作原理
//   std::map 通常以紅黑樹實作，std::unordered_map 通常以分離鏈結的雜湊表實作，
//   正好對應本專案的 RedBlackTree 與 HashTable；std::lower_bound 則對應二分搜尋。
//
//   自製結構使用預先配置的記憶體池，標準容器則預設逐一配置節點，兩者的條件不同。
//   因此透過自訂的配置器，讓標準容器也能使用同一種記憶體池：
//     NodeSource::Heap  與一般使用方式相同，比較「直接拿來用」的差距
//     NodeSource::Pool  記憶體條件相同，比較演算法本身的差距

// 節點的記憶體來源。
enum class NodeSource {
    Heap,  // 逐一向 operator new 要求，即一般使用方式
    Pool   // 與自製結構相同的預先配置記憶體池，用來單獨比較演算法
};

// 供容器共用的配置狀態；bytes 為容器要求的位元組數，不含配置器本身的額外空間。
struct AllocationState {
    MemoryPool* pool = nullptr;
    std::size_t slot_size = 0;
    std::size_t bytes = 0;
};

// 標準容器的配置器：容器需要記憶體時呼叫 allocate，歸還時呼叫 deallocate。
// 容器會將配置器轉換成內部節點的型別，因此以 state 指標共用同一份統計與記憶體池。
template <typename T>
struct BaselineAllocator {
    using value_type = T;

    explicit BaselineAllocator(AllocationState* s) : state(s) {}
    template <typename U>
    BaselineAllocator(const BaselineAllocator<U>& other) : state(other.state) {}

    // 累計容器要求的位元組數，作為記憶體用量。
    T* allocate(std::size_t n) {
        state->bytes += n * sizeof(T);
        return static_cast<T*>(use_pool(n) ? state->pool->allocate()
                                           : ::operator new(n * sizeof(T)));
    }
    void deallocate(T* p, std::size_t n) {
        state->bytes -= n * sizeof(T);
        if (use_pool(n)) {
            state->pool->deallocate(p);
        } else {
            ::operator delete(p);
        }
    }

    // 只有單一節點使用記憶體池；雜湊表的桶陣列與自製版本相同，直接配置。
    bool use_pool(std::size_t n) const {
        return state->pool != nullptr && n == 1 && sizeof(T) > sizeof(void*) &&
               sizeof(T) <= state->slot_size;
    }

    template <typename U>
    bool operator==(const BaselineAllocator<U>& other) const { return state == other.state; }
    template <typename U>
    bool operator!=(const BaselineAllocator<U>& other) const { return state != other.state; }

    AllocationState* state;
};

// 將標準容器包裝成與 HashTable、RedBlackTree 相同的介面，重複鍵同樣只累加次數。
template <typename Container>
class StdIndex {
public:
    StdIndex(std::size_t capacity, NodeSource source);

    void clear();
    void insert(std::int64_t key);
    bool erase(std::int64_t key);
    std::size_t count(std::int64_t key) const;
    bool contains(std::int64_t key) const;
    std::uint64_t sum_range(std::int64_t low, std::int64_t high) const;

    std::size_t unique_size() const { return container_->size(); }
    std::size_t memory_bytes() const { return state_.bytes; }

private:
    std::unique_ptr<MemoryPool> pool_;
    AllocationState state_;
    std::optional<Container> container_;  // 必須在 pool_ 與 state_ 之後宣告，先被解構
};

using BaselinePair = std::pair<const std::int64_t, std::size_t>;
using StdMap = StdIndex<std::map<std::int64_t, std::size_t, std::less<std::int64_t>,
                                 BaselineAllocator<BaselinePair>>>;
using StdUnorderedMap =
    StdIndex<std::unordered_map<std::int64_t, std::size_t, std::hash<std::int64_t>,
                                std::equal_to<std::int64_t>, BaselineAllocator<BaselinePair>>>;

// 以 std::lower_bound 查詢的已排序陣列。
class StdSortedArray {
public:
    explicit StdSortedArray(std::size_t capacity);

    void build(const std::vector<std::int64_t>& values);
    bool contains(std::int64_t value) const;

    std::size_t size() const { return data_.size(); }
    std::size_t memory_bytes() const { return data_.capacity() * sizeof(std::int64_t); }

private:
    std::vector<std::int64_t> data_;
};
