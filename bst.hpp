#pragma once

#include <algorithm>
#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

template <typename T>
class Tree {
public:
    Tree() = default;
    ~Tree() { clear(); }

    Tree(const Tree&) = delete;
    Tree& operator=(const Tree&) = delete;

    bool insert(const T& value);
    bool contains(const T& value) const;
    bool remove(const T& value);
    std::vector<T> in_order() const;
    std::vector<T> pre_order() const;
    std::vector<T> post_order() const;
    int height() const;
    void clear();
    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    std::string drawing() const;

    const T& smallest() const;
    const T& largest() const;

private:
    struct Node {
        T value;
        Node* left = nullptr;
        Node* right = nullptr;
        explicit Node(const T& v) : value(v) {}
    };

    Node* root_ = nullptr;
    std::size_t size_ = 0;

    static bool insert_into(Node*& node, const T& value);
    static bool found_in(const Node* node, const T& value);
    static void walk_in_order(const Node* node, std::vector<T>& out);
    static void walk_pre_order(const Node* node, std::vector<T>& out);
    static void walk_post_order(const Node* node, std::vector<T>& out);
    static int levels(const Node* node);
    static Node* remove_from(Node* node, const T& value, bool& removed);
    static void destroy(Node* node);

    static void draw(const Node* node, int depth, std::ostringstream& out);
};

template <typename T>
bool Tree<T>::insert(const T& value) {
    bool added = insert_into(root_, value);
    if (added) ++size_;
    return added;
}

template <typename T>
bool Tree<T>::contains(const T& value) const {
    return found_in(root_, value);
}

template <typename T>
bool Tree<T>::remove(const T& value) {
    bool removed = false;
    root_ = remove_from(root_, value, removed);
    if (removed) --size_;
    return removed;
}

template <typename T>
std::vector<T> Tree<T>::in_order() const {
    std::vector<T> out;
    walk_in_order(root_, out);
    return out;
}

template <typename T>
std::vector<T> Tree<T>::pre_order() const {
    std::vector<T> out;
    walk_pre_order(root_, out);
    return out;
}

template <typename T>
std::vector<T> Tree<T>::post_order() const {
    std::vector<T> out;
    walk_post_order(root_, out);
    return out;
}

template <typename T>
int Tree<T>::height() const {
    return levels(root_);
}

template <typename T>
void Tree<T>::clear() {
    destroy(root_);
    root_ = nullptr;
    size_ = 0;
}

template <typename T>
std::string Tree<T>::drawing() const {
    if (!root_) return "(empty)\n";
    std::ostringstream out;
    draw(root_, 0, out);
    return out.str();
}

template <typename T>
void Tree<T>::draw(const Node* node, int depth, std::ostringstream& out) {
    if (!node) return;
    draw(node->right, depth + 1, out);
    out << std::string(4 * static_cast<std::size_t>(depth), ' ') << node->value << '\n';
    draw(node->left, depth + 1, out);
}

template <typename T>
bool Tree<T>::insert_into(Node*& node, const T& value) {
    if (!node) {
        node = new Node(value);
        return true;
    }
    if (value < node->value) return insert_into(node->left, value);
    if (node->value < value) return insert_into(node->right, value);
    return false;
}

template <typename T>
bool Tree<T>::found_in(const Node* node, const T& value) {
    while (node) {
        if (value < node->value) {
            node = node->left;
        } else if (node->value < value) {
            node = node->right;
        } else {
            return true;
        }
    }
    return false;
}

template <typename T>
void Tree<T>::walk_in_order(const Node* node, std::vector<T>& out) {
    if (!node) return;
    walk_in_order(node->left, out);
    out.push_back(node->value);
    walk_in_order(node->right, out);
}

template <typename T>
void Tree<T>::walk_pre_order(const Node* node, std::vector<T>& out) {
    if (!node) return;
    out.push_back(node->value);
    walk_pre_order(node->left, out);
    walk_pre_order(node->right, out);
}

template <typename T>
void Tree<T>::walk_post_order(const Node* node, std::vector<T>& out) {
    if (!node) return;
    walk_post_order(node->left, out);
    walk_post_order(node->right, out);
    out.push_back(node->value);
}

template <typename T>
int Tree<T>::levels(const Node* node) {
    if (!node) return 0;
    return 1 + std::max(levels(node->left), levels(node->right));
}

template <typename T>
const T& Tree<T>::smallest() const {
    if (!root_) throw std::out_of_range("the tree is empty");
    const Node* node = root_;
    while (node->left) node = node->left;
    return node->value;
}

template <typename T>
const T& Tree<T>::largest() const {
    if (!root_) throw std::out_of_range("the tree is empty");
    const Node* node = root_;
    while (node->right) node = node->right;
    return node->value;
}

template <typename T>
typename Tree<T>::Node* Tree<T>::remove_from(Node* node, const T& value, bool& removed) {
    if (!node) return nullptr;
    if (value < node->value) {
        node->left = remove_from(node->left, value, removed);
    } else if (node->value < value) {
        node->right = remove_from(node->right, value, removed);
    } else {
        removed = true;
        if (!node->left) {
            Node* right = node->right;
            delete node;
            return right;
        }
        if (!node->right) {
            Node* left = node->left;
            delete node;
            return left;
        }
        Node* min_node = node->right;
        while (min_node->left) min_node = min_node->left;
        node->value = min_node->value;
        node->right = remove_from(node->right, node->value, removed);
    }
    return node;
}

template <typename T>
void Tree<T>::destroy(Node* node) {
    if (!node) return;
    destroy(node->left);
    destroy(node->right);
    delete node;
}