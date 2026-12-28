#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// 6a. 無分支二分搜尋：資料排列與 SortedArray 相同，
// 但以算術取代條件跳躍，避免分支預測錯誤。
//
// 運作原理
//   CPU 遇到 if 時，不等比較結果就先猜測方向並往下執行；猜錯則必須捨棄重來。
//   二分搜尋每一步的方向幾乎隨機，因此經常猜錯。
//
//   原版：    if (中間值 < 目標) 起點 = 中間 + 1; else 終點 = 中間;   必須猜測
//   無分支：  起點 += (中間值 < 目標) x 一半的長度;                    只有計算
//
//   比較的結果是 0 或 1，乘上長度後相加，就能得到新的起點，過程中沒有方向可猜。
//   迴圈次數只由資料量決定，與目標無關，因此迴圈本身的跳躍也很好預測。
//
// 複雜度：與原版相同，查詢 O(log N)、空間每個元素 8 bytes。
// 限制：資料大到放不進快取時，瓶頸會由猜錯方向轉為等待記憶體，優勢因此減少
//   （見 report.md 第 5.3 節）。Eytzinger 版以重新排列與預取改善這一點。
class BranchlessArray {
public:
    explicit BranchlessArray(std::size_t capacity);

    void build(const std::vector<std::int64_t>& values);  // 複製並排序
    bool contains(std::int64_t value) const;

    std::size_t size() const { return data_.size(); }
    std::size_t memory_bytes() const { return data_.capacity() * sizeof(std::int64_t); }

private:
    std::vector<std::int64_t> data_;
};
