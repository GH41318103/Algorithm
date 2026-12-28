// 雜湊表的實作。運作原理見 hash_table.h。
#include "hash_table.h"

#include <new>

HashTable::HashTable(std::size_t capacity, NodeLayout layout)
    : pool_(sizeof(Node), capacity, layout), buckets_(kInitialBuckets, nullptr) {}

void HashTable::clear() {
    pool_.reset();
    // 與新的小陣列交換，才會真正釋放擴容後的大陣列；只呼叫 clear() 不會歸還容量。
    std::vector<Node*>(kInitialBuckets, nullptr).swap(buckets_);
}

// SplitMix64 finalizer：將輸入的每個位元擴散到整個輸出，避免規律鍵值集中碰撞。
// 桶編號只取雜湊值的低位元，若直接使用鍵本身，例如全是 16 的倍數時，
// 在 16 個桶中就會全部落入 0 號桶。
// 「右移再 XOR」把高位元的資訊帶到低位元，「乘以奇數常數」則把低位元的資訊帶到高位元。
std::uint64_t HashTable::hash(std::int64_t key) {
    std::uint64_t x = static_cast<std::uint64_t>(key);
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

// 桶數為 2 的冪次，減 1 後低位元全為 1，AND 的結果等同「雜湊值 % 桶數」。
std::size_t HashTable::bucket_index(std::int64_t key) const {
    return static_cast<std::size_t>(hash(key)) & (buckets_.size() - 1);
}

// 插入：
//   1. 找到對應的桶，沿著串列檢查鍵是否已存在；存在就只累加次數。
//   2. 確定要新增節點時，先檢查負載因子，必要時擴容。
//   3. 將新節點放在串列的開頭，不必走到尾端。
void HashTable::insert(std::int64_t key) {
    std::size_t index = bucket_index(key);
    for (Node* node = buckets_[index]; node != nullptr; node = node->next) {
        if (node->key == key) {
            ++node->count;
            return;
        }
    }

    if (unique_size() >= buckets_.size()) {
        // 桶數改變後，同一個鍵會對應到不同的桶，因此必須重新計算位置。
        rehash(buckets_.size() * 2);
        index = bucket_index(key);
    }
    buckets_[index] = new (pool_.allocate()) Node{key, 1, buckets_[index]};
}

// 查詢：只需檢查對應桶內的節點，其他桶完全不必看。
std::size_t HashTable::count(std::int64_t key) const {
    for (const Node* node = buckets_[bucket_index(key)]; node != nullptr; node = node->next) {
        if (node->key == key) {
            return node->count;
        }
    }
    return 0;
}

// 刪除：link 指向「指向目前節點的那個指標」，可能是桶本身，也可能是前一個節點的 next。
// 因此移除第一個節點與中間節點可以用同一行 *link = node->next 完成，不需要分別處理。
bool HashTable::erase(std::int64_t key) {
    for (Node** link = &buckets_[bucket_index(key)]; *link != nullptr; link = &(*link)->next) {
        Node* node = *link;
        if (node->key == key) {
            if (--node->count == 0) {
                *link = node->next;
                pool_.deallocate(node);
            }
            return true;
        }
    }
    return false;
}

// 範圍查詢：雜湊後相鄰的鍵不再相鄰，只能檢查每個桶的每個節點，O(N + 桶數)。
std::uint64_t HashTable::sum_range(std::int64_t low, std::int64_t high) const {
    std::uint64_t total = 0;
    for (const Node* node : buckets_) {
        for (; node != nullptr; node = node->next) {
            if (low <= node->key && node->key <= high) {
                total += static_cast<std::uint64_t>(node->key) * node->count;
            }
        }
    }
    return total;
}

// 擴容：建立兩倍大的桶陣列，將每個節點搬到新的桶。
// 只改變節點的 next 指標，不複製節點，也不重新配置記憶體。
// 單次為 O(N)，但每次桶數加倍，下次擴容前要再插入同樣多的資料，因此插入均攤仍為 O(1)。
void HashTable::rehash(std::size_t new_bucket_count) {
    std::vector<Node*> old_buckets(new_bucket_count, nullptr);
    old_buckets.swap(buckets_);
    for (Node* node : old_buckets) {
        while (node != nullptr) {
            // 先記住下一個節點，因為接下來會改寫 node->next。
            Node* next = node->next;
            // 插入到新桶的開頭。
            Node*& bucket = buckets_[bucket_index(node->key)];
            node->next = bucket;
            bucket = node;
            node = next;
        }
    }
}

// 節點加上桶陣列的指標。
std::size_t HashTable::memory_bytes() const {
    return pool_.used_bytes() + buckets_.capacity() * sizeof(Node*);
}
