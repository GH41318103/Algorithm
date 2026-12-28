// 各演算法的測試包裝與登錄表。
//
// LinearCase、IndexCase、BinarySearchCase 與 SortCase 對應四種測試方式，
// 以樣板套用到介面相同的結構，因此新增一種結構時通常不必另寫測試。
#include "benchmark_case.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "array_list.h"
#include "binary_search.h"
#include "branchless_search.h"
#include "eytzinger_search.h"
#include "hash_table.h"
#include "linked_list.h"
#include "merge_sort.h"
#include "red_black_tree.h"
#include "std_baseline.h"
#include "unrolled_linked_list.h"

namespace {

// 執行所有查詢並計算命中次數。命中數既是可比對的結果，也避免編譯器省略查詢。
template <typename Container>
std::uint64_t count_hits(const Container& container, const std::vector<std::int64_t>& queries) {
    std::uint64_t hits = 0;
    for (std::int64_t query : queries) {
        hits += container.contains(query) ? 1 : 0;
    }
    return hits;
}

// 線性結構：建立、完整走訪、線性搜尋。
template <typename List>
class LinearCase : public BenchmarkCase {
public:
    template <typename... Args>
    explicit LinearCase(const Dataset& dataset, Args... args)
        : dataset_(dataset), list_(dataset.values.size(), args...) {}

    std::vector<std::string> operations() const override {
        return {"build", "traverse", "search"};
    }

    // 建立之前先清空，每次都從空的結構開始。
    void before_run(const std::string& operation) override {
        if (operation == "build") {
            list_.clear();
        }
    }

    void run(const std::string& operation) override {
        if (operation == "build") {
            for (std::int64_t value : dataset_.values) {
                list_.push_back(value);
            }
            result_ = list_.size();
        } else if (operation == "traverse") {
            result_ = list_.sum();
        } else {
            result_ = count_hits(list_, dataset_.linear_queries);
        }
    }

    std::uint64_t result() const override { return result_; }
    std::size_t memory_bytes() const override { return list_.memory_bytes(); }

private:
    const Dataset& dataset_;
    List list_;
    std::uint64_t result_ = 0;
};

// 以逐筆插入建立的搜尋結構：雜湊表、紅黑樹與對應的標準容器。
template <typename Index>
class IndexCase : public BenchmarkCase {
public:
    template <typename Placement>  // NodeLayout 或 NodeSource
    IndexCase(const Dataset& dataset, Placement placement)
        : dataset_(dataset), index_(dataset.values.size(), placement) {}

    std::vector<std::string> operations() const override { return {"build", "search"}; }

    // 與線性結構相同，每次建立都從空的結構開始。
    void before_run(const std::string& operation) override {
        if (operation == "build") {
            index_.clear();
        }
    }

    void run(const std::string& operation) override {
        if (operation == "build") {
            for (std::int64_t value : dataset_.values) {
                index_.insert(value);
            }
            result_ = dataset_.values.size();
        } else {
            result_ = count_hits(index_, dataset_.index_queries);
        }
    }

    std::uint64_t result() const override { return result_; }
    std::size_t memory_bytes() const override { return index_.memory_bytes(); }

private:
    const Dataset& dataset_;
    Index index_;
    std::uint64_t result_ = 0;
};

// 二分搜尋與其改良版：build 為複製並排序整個陣列。
template <typename SearchArray>
class BinarySearchCase : public BenchmarkCase {
public:
    explicit BinarySearchCase(const Dataset& dataset)
        : dataset_(dataset), array_(dataset.values.size()) {}

    std::vector<std::string> operations() const override { return {"build", "search"}; }
    // build() 會覆寫整個陣列，因此不需要事先清空。
    void before_run(const std::string&) override {}

    void run(const std::string& operation) override {
        if (operation == "build") {
            array_.build(dataset_.values);
            result_ = array_.size();
        } else {
            result_ = count_hits(array_, dataset_.index_queries);
        }
    }

    std::uint64_t result() const override { return result_; }
    std::size_t memory_bytes() const override { return array_.memory_bytes(); }

private:
    const Dataset& dataset_;
    SearchArray array_;
    std::uint64_t result_ = 0;
};

// 排序：每次計時前還原未排序的輸入。
class SortCase : public BenchmarkCase {
public:
    using Sorter = std::function<void(std::vector<std::int64_t>&, std::vector<std::int64_t>&)>;

    // buffer_size 為合併排序的暫存元素數；extra_bytes 為其他固定輔助空間。
    SortCase(const Dataset& dataset, Sorter sorter, std::size_t buffer_size,
             std::size_t extra_bytes)
        : dataset_(dataset),
          sorter_(std::move(sorter)),
          data_(dataset.values.size()),
          buffer_(buffer_size),
          extra_bytes_(extra_bytes) {}

    std::vector<std::string> operations() const override { return {"sort"}; }

    // 排序會改變資料，不還原的話，第二次就會變成排序已經排好的資料。
    void before_run(const std::string&) override {
        std::copy(dataset_.values.begin(), dataset_.values.end(), data_.begin());
    }

    void run(const std::string&) override { sorter_(data_, buffer_); }

    // 確認輸出為升序，再計算摘要。只檢查升序並不足夠，因為遺失或重複的元素也可能是升序。
    std::uint64_t result() const override {
        if (!std::is_sorted(data_.begin(), data_.end())) {
            throw std::runtime_error("排序結果錯誤：輸出不是升序");
        }
        // 與順序相關的雜湊（FNV-1a 形式），用來比對兩種排序的輸出內容。
        std::uint64_t digest = 14695981039346656037ULL;
        for (std::int64_t value : data_) {
            digest = (digest ^ static_cast<std::uint64_t>(value)) * 1099511628211ULL;
        }
        return digest;
    }

    std::size_t memory_bytes() const override {
        return (data_.size() + buffer_.size()) * sizeof(std::int64_t) + extra_bytes_;
    }

private:
    const Dataset& dataset_;
    Sorter sorter_;
    std::vector<std::int64_t> data_;
    std::vector<std::int64_t> buffer_;
    std::size_t extra_bytes_;
};

}  // namespace

// 登錄表：每一筆為類別、名稱、設定說明，以及建立測試的函式。
std::vector<CaseInfo> make_all_cases(const CaseConfig& config) {
    const NodeLayout layout = config.node_layout;
    const PivotStrategy pivot = config.pivot;
    const std::string layout_variant = std::string("layout=") + to_string(layout);
    const std::string pivot_variant = std::string("pivot=") + to_string(pivot);

    return {
        {"Linear", "Array", "",
         [](const Dataset& d) { return std::make_unique<LinearCase<ArrayList>>(d); }},
        {"Linear", "LinkedList", layout_variant,
         [=](const Dataset& d) { return std::make_unique<LinearCase<LinkedList>>(d, layout); }},
        {"Linear", "UnrolledLinkedList", layout_variant,
         [=](const Dataset& d) {
             return std::make_unique<LinearCase<UnrolledLinkedList>>(d, layout);
         }},
        {"Search", "HashTable", layout_variant,
         [=](const Dataset& d) { return std::make_unique<IndexCase<HashTable>>(d, layout); }},
        {"Search", "RedBlackTree", layout_variant,
         [=](const Dataset& d) { return std::make_unique<IndexCase<RedBlackTree>>(d, layout); }},
        {"Search", "BinarySearch", "",
         [](const Dataset& d) { return std::make_unique<BinarySearchCase<SortedArray>>(d); }},
        {"Sort", "QuickSort", pivot_variant,
         [=](const Dataset& d) {
             return std::make_unique<SortCase>(
                 d,
                 [=](std::vector<std::int64_t>& data, std::vector<std::int64_t>&) {
                     quick_sort(data.data(), data.size(), pivot);
                 },
                 0, quick_sort_auxiliary_bytes());
         }},
        {"Sort", "MergeSort", "",
         [](const Dataset& d) {
             return std::make_unique<SortCase>(
                 d,
                 [](std::vector<std::int64_t>& data, std::vector<std::int64_t>& buffer) {
                     merge_sort(data.data(), buffer.data(), data.size());
                 },
                 d.values.size(), 0);
         }},

        // 以下為對照組與改良版
        {"Search", "BranchlessSearch", "",
         [](const Dataset& d) { return std::make_unique<BinarySearchCase<BranchlessArray>>(d); },
         true},
        {"Search", "EytzingerSearch", "",
         [](const Dataset& d) { return std::make_unique<BinarySearchCase<EytzingerArray>>(d); },
         true},
        {"Search", "StdLowerBound", "",
         [](const Dataset& d) { return std::make_unique<BinarySearchCase<StdSortedArray>>(d); },
         true},
        {"Search", "StdUnorderedMap", "nodes=heap",
         [](const Dataset& d) {
             return std::make_unique<IndexCase<StdUnorderedMap>>(d, NodeSource::Heap);
         },
         true},
        {"Search", "StdUnorderedMapPool", "nodes=pool",
         [](const Dataset& d) {
             return std::make_unique<IndexCase<StdUnorderedMap>>(d, NodeSource::Pool);
         },
         true},
        {"Search", "StdMap", "nodes=heap",
         [](const Dataset& d) { return std::make_unique<IndexCase<StdMap>>(d, NodeSource::Heap); },
         true},
        {"Search", "StdMapPool", "nodes=pool",
         [](const Dataset& d) { return std::make_unique<IndexCase<StdMap>>(d, NodeSource::Pool); },
         true},
        {"Sort", "StdSort", "",
         [](const Dataset& d) {
             return std::make_unique<SortCase>(
                 d,
                 [](std::vector<std::int64_t>& data, std::vector<std::int64_t>&) {
                     std::sort(data.begin(), data.end());
                 },
                 0, 0);
         },
         true},
        // std::stable_sort 自行配置約 N/2 個元素的暫存空間，時間包含這次配置。
        {"Sort", "StdStableSort", "",
         [](const Dataset& d) {
             return std::make_unique<SortCase>(
                 d,
                 [](std::vector<std::int64_t>& data, std::vector<std::int64_t>&) {
                     std::stable_sort(data.begin(), data.end());
                 },
                 0, (d.values.size() + 1) / 2 * sizeof(std::int64_t));
         },
         true},
    };
}
