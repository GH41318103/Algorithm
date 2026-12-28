// 紅黑樹的實作。運作原理與性質 1 至 3 見 red_black_tree.h。
#include "red_black_tree.h"

#include <initializer_list>
#include <new>

RedBlackTree::RedBlackTree(std::size_t capacity, NodeLayout layout)
    : pool_(sizeof(Node), capacity, layout) {}

void RedBlackTree::clear() {
    pool_.reset();
    root_ = nullptr;
}

// 插入：
//   1. 依大小往下走，找到空位；途中遇到相同的鍵就只累加次數。
//   2. 在空位建立紅色節點。塗紅色不會改變任何路徑的黑色節點數，性質 3 仍然成立，
//      只可能違反性質 2（父節點也是紅色）。
//   3. 由 fix_after_insert 修正。
void RedBlackTree::insert(std::int64_t key) {
    Node* parent = nullptr;
    Node* current = root_;
    while (current != nullptr) {
        parent = current;
        if (key < current->key) {
            current = current->left;
        } else if (current->key < key) {
            current = current->right;
        } else {
            ++current->count;
            return;
        }
    }

    Node* node = new (pool_.allocate()) Node{key, parent, nullptr, nullptr, 1, Color::Red};
    if (parent == nullptr) {
        root_ = node;
    } else if (key < parent->key) {
        parent->left = node;
    } else {
        parent->right = node;
    }
    fix_after_insert(node);
}

// 查詢：與節點比較，較小往左、較大往右，走到空位代表不存在。
std::size_t RedBlackTree::count(std::int64_t key) const {
    const Node* node = root_;
    while (node != nullptr) {
        if (key < node->key) {
            node = node->left;
        } else if (node->key < key) {
            node = node->right;
        } else {
            return node->count;
        }
    }
    return 0;
}

// 範圍查詢：樹保有大小順序，只需走訪範圍內的節點，不必看其他資料。
std::uint64_t RedBlackTree::sum_range(std::int64_t low, std::int64_t high) const {
    // 先找出第一個 >= low 的節點，再依中序往後走。
    const Node* node = nullptr;
    for (const Node* current = root_; current != nullptr;) {
        if (current->key < low) {
            current = current->right;
        } else {
            node = current;
            current = current->left;
        }
    }
    std::uint64_t total = 0;
    while (node != nullptr && node->key <= high) {
        total += static_cast<std::uint64_t>(node->key) * node->count;
        // 移到下一個較大的鍵（中序後繼）：
        //   有右子樹時，下一個是右子樹中最左邊的節點；
        //   沒有右子樹時，往上走到第一個「從左側上來」的祖先。
        if (node->right != nullptr) {
            node = node->right;
            while (node->left != nullptr) {
                node = node->left;
            }
        } else {
            const Node* child = node;
            node = node->parent;
            while (node != nullptr && node->right == child) {
                child = node;
                node = node->parent;
            }
        }
    }
    return total;
}

// 刪除：
//   1. 找到節點；出現次數大於 1 時只減少次數，不必改變樹的結構。
//   2. 有兩個子節點時，改為刪除後繼節點，因此實際移除的節點最多只有一個子節點。
//   3. 移除黑色節點會讓該路徑少一個黑色節點，違反性質 3，由 fix_before_erase 修正。
bool RedBlackTree::erase(std::int64_t key) {
    Node* node = root_;
    while (node != nullptr && node->key != key) {
        node = key < node->key ? node->left : node->right;
    }
    if (node == nullptr) {
        return false;
    }
    if (--node->count > 0) {
        return true;
    }

    if (node->left != nullptr && node->right != nullptr) {
        // 有兩個子節點：搬來後繼節點的內容，改為刪除後繼節點（最多一個子節點）。
        Node* successor = node->right;
        while (successor->left != nullptr) {
            successor = successor->left;
        }
        node->key = successor->key;
        node->count = successor->count;
        node = successor;
    }

    Node* child = node->left != nullptr ? node->left : node->right;
    if (child != nullptr) {
        // 只有一個子節點時，本身必為黑、子節點必為紅，子節點轉黑即可。
        replace_child(node, child);
        child->color = Color::Black;
    } else {
        // 沒有子節點。紅色可以直接移除；黑色必須先修正平衡。
        if (node->color == Color::Black) {
            fix_before_erase(node);
        }
        // 修正完成後，將節點從父節點取下。
        if (node->parent == nullptr) {
            root_ = nullptr;
        } else if (node->parent->left == node) {
            node->parent->left = nullptr;
        } else {
            node->parent->right = nullptr;
        }
    }
    pool_.deallocate(node);
    return true;
}

// 讓 new_child 取代 old_child 在其父節點（或根）的位置。
void RedBlackTree::replace_child(Node* old_child, Node* new_child) {
    Node* parent = old_child->parent;
    new_child->parent = parent;
    if (parent == nullptr) {
        root_ = new_child;
    } else if (parent->left == old_child) {
        parent->left = new_child;
    } else {
        parent->right = new_child;
    }
}

// 左旋：右子節點 pivot 上升，取代 node 的位置，node 成為它的左子節點。
// pivot 原本的左子樹介於兩者之間，因此改接到 node 的右側。
void RedBlackTree::rotate_left(Node* node) {
    Node* pivot = node->right;
    node->right = pivot->left;
    if (pivot->left != nullptr) {
        pivot->left->parent = node;
    }
    replace_child(node, pivot);
    pivot->left = node;
    node->parent = pivot;
}

// 右旋：左旋的鏡像。
void RedBlackTree::rotate_right(Node* node) {
    Node* pivot = node->left;
    node->left = pivot->right;
    if (pivot->right != nullptr) {
        pivot->right->parent = node;
    }
    replace_child(node, pivot);
    pivot->right = node;
    node->parent = pivot;
}

// 插入後的修正：node 與父節點都是紅色時，依叔節點（父節點的兄弟）的顏色處理。
//
//   情況 1（叔節點為紅）：父、叔轉黑，祖父轉紅。
//     祖父以下已符合性質，但祖父變紅後可能與更上層衝突，因此繼續往上檢查。
//
//   情況 2（叔節點為黑，node 位於內側）：先旋轉父節點，把 node 換到外側，變成情況 3。
//
//   情況 3（叔節點為黑，node 位於外側）：旋轉祖父並交換顏色，完成。
//
//             祖父黑                 父黑
//             /    \                /    \          旋轉後頂端仍為黑色，
//          父紅    叔黑   ---->   node紅  祖父紅      不會再影響上層
//          /                                 \       叔節點改接在祖父之下
//       node紅                               叔黑
//
//   情況 1 最多往上走 O(log N) 次，旋轉最多兩次。
void RedBlackTree::fix_after_insert(Node* node) {
    // 父節點為紅色時必定不是根，因此祖父節點一定存在。
    while (node->parent != nullptr && node->parent->color == Color::Red) {
        Node* parent = node->parent;
        Node* grandparent = parent->parent;
        // 左右兩側的處理互為鏡像，先記下父節點位於祖父的哪一側。
        const bool parent_is_left = (parent == grandparent->left);
        Node* uncle = parent_is_left ? grandparent->right : grandparent->left;

        if (uncle != nullptr && uncle->color == Color::Red) {
            // 情況 1：叔節點為紅，變色後繼續往上檢查。
            parent->color = Color::Black;
            uncle->color = Color::Black;
            grandparent->color = Color::Red;
            node = grandparent;
            continue;
        }

        if (parent_is_left) {
            if (node == parent->right) {  // 情況 2：先轉為外側
                rotate_left(parent);
                parent = node;
            }
            rotate_right(grandparent);  // 情況 3
        } else {
            // 父節點位於右側：與上方相同，左右對調。
            if (node == parent->left) {
                rotate_right(parent);
                parent = node;
            }
            rotate_left(grandparent);
        }
        parent->color = Color::Black;
        grandparent->color = Color::Red;
        break;
    }
    // 情況 1 可能把根節點變紅，最後一律轉黑，維持性質 1。
    root_->color = Color::Black;
}

// 即將移除黑色葉節點 node，先調整使其路徑少一個黑節點後仍然平衡。
//
// 做法是從兄弟節點那一側借一個黑色節點，或讓兩側同時減少一個。
// 以下的「近」與「遠」是指兄弟節點的子節點中，離 node 較近與較遠的一個。
//
//   情況 1（兄弟為紅）：旋轉父節點，讓 node 有一個黑色的兄弟，再依以下情況處理。
//   情況 2（兄弟的子節點都是黑）：兄弟轉紅，兩側同時少一個黑色節點；
//     父節點為紅時轉黑即可補足，為黑則把問題交給上一層。
//   情況 3（遠的為黑、近的為紅）：旋轉兄弟節點，把紅色換到遠的一側，變成情況 4。
//   情況 4（遠的為紅）：旋轉父節點，兄弟取代父節點的位置與顏色，
//     父節點與遠的子節點轉黑，剛好補足 node 這一側少掉的黑色節點，完成。
//
//   情況 2 最多往上走 O(log N) 次，旋轉最多三次。
void RedBlackTree::fix_before_erase(Node* node) {
    const auto is_black = [](const Node* n) { return n == nullptr || n->color == Color::Black; };
    while (node->parent != nullptr && node->color == Color::Black) {
        Node* parent = node->parent;
        const bool node_is_left = (parent->left == node);
        // 往 node 的方向旋轉：node 在左側就左旋，在右側就右旋，因此左右兩側可共用同一段程式。
        const auto rotate_toward_node = [&](Node* n) {
            node_is_left ? rotate_left(n) : rotate_right(n);
        };
        Node* sibling = node_is_left ? parent->right : parent->left;  // 必定存在

        if (sibling->color == Color::Red) {
            // 情況 1：轉成黑色兄弟節點再處理。
            sibling->color = Color::Black;
            parent->color = Color::Red;
            rotate_toward_node(parent);
            sibling = node_is_left ? parent->right : parent->left;
        }
        Node* near = node_is_left ? sibling->left : sibling->right;
        Node* far = node_is_left ? sibling->right : sibling->left;
        if (is_black(near) && is_black(far)) {
            // 情況 2：兄弟節點轉紅，缺少的黑節點往上推。
            sibling->color = Color::Red;
            node = parent;
            continue;
        }
        if (is_black(far)) {
            // 情況 3：把紅色姪節點轉到外側。
            near->color = Color::Black;
            sibling->color = Color::Red;
            node_is_left ? rotate_right(sibling) : rotate_left(sibling);
            far = sibling;
            sibling = near;
        }
        // 情況 4：旋轉後補足黑節點，完成。
        sibling->color = parent->color;
        parent->color = Color::Black;
        far->color = Color::Black;
        rotate_toward_node(parent);
        return;
    }
    // 迴圈結束代表走到根節點，或遇到紅色節點；將它塗黑即可補足少掉的黑色節點。
    node->color = Color::Black;
}

// 遞迴檢查性質 2、性質 3、鍵的大小順序與 parent 指標，並回傳黑色節點數。
// 任何一項不符就回傳 -1，並一路傳回根節點。只供測試使用，不影響評測。
int RedBlackTree::black_height(const Node* node) {
    if (node == nullptr) {
        return 1;
    }
    for (const Node* child : {node->left, node->right}) {
        if (child == nullptr) {
            continue;
        }
        if (child->parent != node) {
            return -1;
        }
        if (node->color == Color::Red && child->color == Color::Red) {
            return -1;
        }
    }
    // 左子節點必須較小，右子節點必須較大。
    if ((node->left != nullptr && !(node->left->key < node->key)) ||
        (node->right != nullptr && !(node->key < node->right->key))) {
        return -1;
    }
    const int left = black_height(node->left);
    const int right = black_height(node->right);
    // 左右兩側的黑色節點數必須相同（性質 3）。
    if (left < 0 || left != right) {
        return -1;
    }
    return left + (node->color == Color::Black ? 1 : 0);
}

bool RedBlackTree::is_valid() const {
    return root_ == nullptr ||
           (root_->color == Color::Black && root_->parent == nullptr && black_height(root_) > 0);
}
