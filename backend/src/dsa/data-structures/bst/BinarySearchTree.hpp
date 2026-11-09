/**
 * @file BinarySearchTree.hpp
 *
 * Backend DSA component.
 */

#pragma once

#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace dsa {

/**
 * A key-ordered binary search tree.
 *
 * Keys are compared with `Compare` (default std::less). Each node stores
 * a key and a value. Supports insertion, search, removal, in-order traversal,
 * min/max and range queries.
 */
template <typename K, typename V, typename Compare = std::less<K>>
class BinarySearchTree {
public:
    BinarySearchTree() = default;
    ~BinarySearchTree() { clear(); }

    BinarySearchTree(const BinarySearchTree&) = delete;
    BinarySearchTree& operator=(const BinarySearchTree&) = delete;

    /**
     * Insert or replace the value for `key`.
     */
    void insert(const K& key, const V& value) {
        bool inserted = false;
        root_ = insertNode(root_, key, value, inserted);
        if (inserted) {
            ++size_;
        }
    }

    /**
     * Search for a key. Returns std::nullopt if not found.
     */
    std::optional<V> search(const K& key) const {
        Node* node = root_;
        while (node != nullptr) {
            if (Compare{}(key, node->key)) {
                node = node->left;
            } else if (Compare{}(node->key, key)) {
                node = node->right;
            } else {
                return node->value;
            }
        }
        return std::nullopt;
    }

    /**
     * Whether the tree contains `key`.
     */
    bool contains(const K& key) const { return search(key).has_value(); }

    /**
     * Remove a key. Returns true if it existed.
     */
    bool remove(const K& key) {
        bool removed = false;
        root_ = removeNode(root_, key, removed);
        if (removed) {
            --size_;
        }
        return removed;
    }

    /**
     * Smallest key, if any.
     */
    std::optional<K> min() const {
        if (root_ == nullptr) return std::nullopt;
        Node* node = root_;
        while (node->left != nullptr) node = node->left;
        return node->key;
    }

    /**
     * Largest key, if any.
     */
    std::optional<K> max() const {
        if (root_ == nullptr) return std::nullopt;
        Node* node = root_;
        while (node->right != nullptr) node = node->right;
        return node->key;
    }

    /**
     * In-order traversal returning (key, value) pairs in ascending key order.
     */
    std::vector<std::pair<K, V>> inOrder() const {
        std::vector<std::pair<K, V>> result;
        inOrderCollect(root_, result);
        return result;
    }

    /**
     * Keys in [low, high] inclusive, with their values.
     */
    std::vector<std::pair<K, V>> range(const K& low, const K& high) const {
        std::vector<std::pair<K, V>> result;
        rangeCollect(root_, low, high, result);
        return result;
    }

    /**
     * Number of nodes.
     */
    std::size_t size() const { return size_; }

    /**
     * Whether the tree is empty.
     */
    bool empty() const { return root_ == nullptr; }

    /**
     * Remove all nodes.
     */
    void clear() {
        destroy(root_);
        root_ = nullptr;
        size_ = 0;
    }

private:
    struct Node {
        K key;
        V value;
        Node* left = nullptr;
        Node* right = nullptr;
    };

    Node* root_ = nullptr;
    std::size_t size_ = 0;

    Node* insertNode(Node* node, const K& key, const V& value, bool& inserted) {
        if (node == nullptr) {
            inserted = true;
            return new Node{key, value, nullptr, nullptr};
        }
        if (Compare{}(key, node->key)) {
            node->left = insertNode(node->left, key, value, inserted);
        } else if (Compare{}(node->key, key)) {
            node->right = insertNode(node->right, key, value, inserted);
        } else {
            node->value = value;
            inserted = false;
        }
        return node;
    }

    Node* removeNode(Node* node, const K& key, bool& removed) {
        if (node == nullptr) return nullptr;
        if (Compare{}(key, node->key)) {
            node->left = removeNode(node->left, key, removed);
        } else if (Compare{}(node->key, key)) {
            node->right = removeNode(node->right, key, removed);
        } else {
            removed = true;
            if (node->left == nullptr) {
                Node* r = node->right;
                delete node;
                return r;
            }
            if (node->right == nullptr) {
                Node* l = node->left;
                delete node;
                return l;
            }
 /**
  * two children: replace with in-order successor
  */
            Node* succ = node->right;
            while (succ->left != nullptr) succ = succ->left;
            node->key = succ->key;
            node->value = succ->value;
            bool dummy = false;
            node->right = removeNode(node->right, succ->key, dummy);
        }
        return node;
    }

    void inOrderCollect(Node* node, std::vector<std::pair<K, V>>& out) const {
        if (node == nullptr) return;
        inOrderCollect(node->left, out);
        out.emplace_back(node->key, node->value);
        inOrderCollect(node->right, out);
    }

    void rangeCollect(Node* node, const K& low, const K& high, std::vector<std::pair<K, V>>& out) const {
        if (node == nullptr) return;
        if (!Compare{}(node->key, low)) {
            rangeCollect(node->left, low, high, out);
        }
        if (!Compare{}(node->key, low) && !Compare{}(high, node->key)) {
            out.emplace_back(node->key, node->value);
        }
        if (!Compare{}(high, node->key)) {
            rangeCollect(node->right, low, high, out);
        }
    }

    void destroy(Node* node) {
        if (node == nullptr) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }
};

}