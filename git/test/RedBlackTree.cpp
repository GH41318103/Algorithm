// Red-Black Tree Algorithm Implementation in C++
// This implementation is based on the algorithm described in "Introduction to Algorithms" by Cormen, Leiserson, Rivest, and Stein (CLRS).

#include <iostream>

#define RED 0
#define BLACK 1

using namespace std;

namespace RedBlackTree {

    struct Node {
        int data;
        bool color;
        Node* left, * right, * parent;

        Node(int data) : data(data), color(RED), left(nullptr), right(nullptr), parent(nullptr) {}
    };

    class RBTree {
    private:
        Node* root;

        void rotateLeft(Node*& node) {
            Node* rightChild = node->right;
            node->right = rightChild->left;

            if (node->right != nullptr)
                node->right->parent = node;

            rightChild->parent = node->parent;

            if (node->parent == nullptr)
                root = rightChild;
            else if (node == node->parent->left)
                node->parent->left = rightChild;
            else
                node->parent->right = rightChild;

            rightChild->left = node;
            node->parent = rightChild;
        }

        void rotateRight(Node*& node) {
            Node* leftChild = node->left;
            node->left = leftChild->right;

            if (node->left != nullptr)
                node->left->parent = node;

            leftChild->parent = node->parent;

            if (node->parent == nullptr)
                root = leftChild;
            else if (node == node->parent->left)
                node->parent->left = leftChild;
            else
                node->parent->right = leftChild;

            leftChild->right = node;
            node->parent = leftChild;
        }

        void fixViolation(Node*& node) {
            Node* parentNode = nullptr;
            Node* grandParentNode = nullptr;

            while ((node != root) && (node->color == RED) && (node->parent->color == RED)) {
                parentNode = node->parent;
                grandParentNode = parentNode->parent;

                // Case A: Parent is left child of Grandparent
                if (parentNode == grandParentNode->left) {
                    Node* uncleNode = grandParentNode->right;

                    // Case 1: Uncle is RED
                    if (uncleNode != nullptr && uncleNode->color == RED) {
                        grandParentNode->color = RED;
                        parentNode->color = BLACK;
                        uncleNode->color = BLACK;
                        node = grandParentNode;
                    } else {
                        // Case 2: Node is right child
                        if (node == parentNode->right) {
                            rotateLeft(parentNode);
                            node = parentNode;
                            parentNode = node->parent;
                        }
                        // Case 3: Node is left child
                        rotateRight(grandParentNode);
                        swap(parentNode->color, grandParentNode->color);
                        node = parentNode;
                    }
                } else { // Case B: Parent is right child of Grandparent
                    Node* uncleNode = grandParentNode->left;

                    // Case 1: Uncle is RED
                    if ((uncleNode != nullptr) && (uncleNode->color == RED)) {
                        grandParentNode->color = RED;
                        parentNode->color = BLACK;
                        uncleNode->color = BLACK;
                        node = grandParentNode;
                    } else {
                        // Case 2: Node is left child
                        if (node == parentNode->left) {
                            rotateRight(parentNode);
                            node = parentNode;
                            parentNode = node->parent;
                        }
                        // Case 3: Node is right child
                        rotateLeft(grandParentNode);
                        swap(parentNode->color, grandParentNode->color);
                        node = parentNode;
                    }
                }
            }
            root->color = BLACK;
        }

    public:
        RBTree() : root(nullptr) {}

        void insert(const int& data) {
            Node* newNode = new Node(data);
            if (root == nullptr) {
                newNode->color = BLACK;
                root = newNode;
            } else {
                Node* parentNode = nullptr;
                Node* currentNode = root;

                while (currentNode != nullptr) {
                    parentNode = currentNode;
                    if (newNode->data < currentNode->data)
                        currentNode = currentNode->left;
                    else
                        currentNode = currentNode->right;
                }

                newNode->parent = parentNode;

                if (newNode->data < parentNode->data)
                    parentNode->left = newNode;
                else
                    parentNode->right = newNode;

                fixViolation(newNode);
            }
        }

        void inorderHelper(Node* node) {
            if (node == nullptr)
                return;

            inorderHelper(node->left);
            cout << node->data << " ";
            inorderHelper(node->right);
        }

        void inorder() {
            inorderHelper(root);
            cout << endl;
        }

        Node* getRoot() {
            return root;
        }

    };

}

namespace RedBlackTree {
    void testRedBlackTree() {
        RBTree tree;

        tree.insert(10);
        tree.insert(20);
        tree.insert(30);
        tree.insert(15);

        cout << "Inorder Traversal of Created Tree: ";
        tree.inorder();
    }
}

namespace TestUtils {
    void testRedBlackTree() {
        RedBlackTree::testRedBlackTree();
    }
}

int main() {
    TestUtils::testRedBlackTree();
    return 0;
}