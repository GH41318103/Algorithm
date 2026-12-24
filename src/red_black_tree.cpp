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
