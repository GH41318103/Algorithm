#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// 1. 陣列：所有元素存放於一塊連續記憶體。
//
// 運作原理
//   元素一個接一個排列，第 i 個元素的位址就是「起始位址 + i x 8」，不需要指標。
//
//     位址   +0    +8    +16   +24   ...   +56  | +64 ...
//          [ v0 ][ v1 ][ v2 ][ v3 ] ... [ v7 ] | [ v8 ] ...
//           <------- 一條 64 bytes 的 cache line ------->
//
//   CPU 每次從記憶體載入一整條 cache line，因此讀取 v0 時，v1 到 v7 也一起進入快取；
//   循序讀取的規律又很容易被硬體預取器猜中，這是陣列走訪快的主要原因。
//
// 複雜度：push_back 均攤 O(1)、sum 與 contains 為 O(N)。
// 空間：每個元素 8 bytes，沒有指標等額外負擔。
// 代價：在中間插入或刪除時，必須搬移後方所有元素。
class ArrayList {
public:
    explicit ArrayList(std::size_t capacity);

    void clear() { data_.clear(); }
    void push_back(std::int64_t value) { data_.push_back(value); }

    std::uint64_t sum() const;                 // 完整走訪
    bool contains(std::int64_t value) const;   // 線性搜尋

    std::size_t size() const { return data_.size(); }
    std::size_t memory_bytes() const;

private:
    std::vector<std::int64_t> data_;
};
