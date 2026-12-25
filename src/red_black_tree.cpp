#include "red_black_tree.h"

#include <initializer_list>
#include <new>

RedBlackTree::RedBlackTree(std::size_t capacity, NodeLayout layout)
    : pool_(sizeof(Node), capacity, layout) {}

void RedBlackTree::clear() {
    pool_.reset();
    root_ = nullptr;
}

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
        if (node->color == Color::Black) {
            fix_before_erase(node);
        }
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

void RedBlackTree::fix_after_insert(Node* node) {
    // 父節點為紅色時必定不是根，因此祖父節點一定存在。
    while (node->parent != nullptr && node->parent->color == Color::Red) {
        Node* parent = node->parent;
        Node* grandparent = parent->parent;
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
    root_->color = Color::Black;
}

// 即將移除黑色葉節點 node，先調整使其路徑少一個黑節點後仍然平衡。
void RedBlackTree::fix_before_erase(Node* node) {
    const auto is_black = [](const Node* n) { return n == nullptr || n->color == Color::Black; };
    while (node->parent != nullptr && node->color == Color::Black) {
        Node* parent = node->parent;
        const bool node_is_left = (parent->left == node);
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
    node->color = Color::Black;
}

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
    if ((node->left != nullptr && !(node->left->key < node->key)) ||
        (node->right != nullptr && !(node->key < node->right->key))) {
        return -1;
    }
    const int left = black_height(node->left);
    const int right = black_height(node->right);
    if (left < 0 || left != right) {
        return -1;
    }
    return left + (node->color == Color::Black ? 1 : 0);
}

bool RedBlackTree::is_valid() const {
    return root_ == nullptr ||
           (root_->color == Color::Black && root_->parent == nullptr && black_height(root_) > 0);
}
