/**
 * Binary Search Tree for ordered data storage and retrieval.
 *
 * Maintains elements in sorted order according to a key function.
 * Supports insertion, search, deletion, and ordered traversal.
 *
 * Time complexity (average):   Time complexity (worst — unbalanced):
 *   insert    O(log n)            O(n)
 *   search    O(log n)            O(n)
 *   remove    O(log n)            O(n)
 *   inOrder   O(n)                O(n)
 *
 * Used in the application for:
 *   - Aggregating duplicate price levels and returning them in sorted order
 *     for the frontend order book (features/order-book/orderBookSlice.js)
 *   - Searching for an existing price level before merging quantity
 */
export class BinarySearchTree {
    root = null;
    compare;
    keyFn;
    /**
     * @param keyFn - Extracts the sort key from a value.
     * @param comparator - Compares two keys. Default is numeric ascending.
     */
    constructor(keyFn, comparator) {
        this.keyFn = keyFn;
        this.compare = comparator ?? ((a, b) => a - b);
    }
    /** Number of nodes in the tree. */
    get size() {
        return this.countNodes(this.root);
    }
    /** Insert a value. O(log n) average */
    insert(value) {
        const key = this.keyFn(value);
        this.root = this.insertNode(this.root, key, value);
    }
    /** Search for a value by key. Returns undefined if not found. O(log n) average */
    search(key) {
        const node = this.searchNode(this.root, key);
        return node?.value;
    }
    /** Remove a node by key. O(log n) average */
    remove(key) {
        this.root = this.removeNode(this.root, key);
    }
    /** Return all values in ascending key order. O(n) */
    inOrder() {
        const result = [];
        this.inOrderTraversal(this.root, result);
        return result;
    }
    /** Return the minimum value. */
    min() {
        const node = this.findMin(this.root);
        return node?.value;
    }
    /** Return the maximum value. */
    max() {
        const node = this.findMax(this.root);
        return node?.value;
    }
    /** Return values whose keys fall within [low, high]. */
    range(low, high) {
        const result = [];
        this.rangeTraversal(this.root, low, high, result);
        return result;
    }
    /** Remove all nodes. */
    clear() {
        this.root = null;
    }
    insertNode(node, key, value) {
        if (node === null)
            return { key, value, left: null, right: null };
        const cmp = this.compare(key, node.key);
        if (cmp < 0) {
            node.left = this.insertNode(node.left, key, value);
        }
        else if (cmp > 0) {
            node.right = this.insertNode(node.right, key, value);
        }
        else {
            node.value = value;
        }
        return node;
    }
    searchNode(node, key) {
        if (node === null)
            return null;
        const cmp = this.compare(key, node.key);
        if (cmp === 0)
            return node;
        if (cmp < 0)
            return this.searchNode(node.left, key);
        return this.searchNode(node.right, key);
    }
    removeNode(node, key) {
        if (node === null)
            return null;
        const cmp = this.compare(key, node.key);
        if (cmp < 0) {
            node.left = this.removeNode(node.left, key);
        }
        else if (cmp > 0) {
            node.right = this.removeNode(node.right, key);
        }
        else {
            if (node.left === null)
                return node.right;
            if (node.right === null)
                return node.left;
            const successor = this.findMin(node.right);
            node.key = successor.key;
            node.value = successor.value;
            node.right = this.removeNode(node.right, successor.key);
        }
        return node;
    }
    findMin(node) {
        if (node === null)
            return null;
        let current = node;
        while (current.left !== null)
            current = current.left;
        return current;
    }
    findMax(node) {
        if (node === null)
            return null;
        let current = node;
        while (current.right !== null)
            current = current.right;
        return current;
    }
    inOrderTraversal(node, result) {
        if (node === null)
            return;
        this.inOrderTraversal(node.left, result);
        result.push(node.value);
        this.inOrderTraversal(node.right, result);
    }
    rangeTraversal(node, low, high, result) {
        if (node === null)
            return;
        if (this.compare(node.key, low) > 0) {
            this.rangeTraversal(node.left, low, high, result);
        }
        if (this.compare(node.key, low) >= 0 && this.compare(node.key, high) <= 0) {
            result.push(node.value);
        }
        if (this.compare(node.key, high) < 0) {
            this.rangeTraversal(node.right, low, high, result);
        }
    }
    countNodes(node) {
        if (node === null)
            return 0;
        return 1 + this.countNodes(node.left) + this.countNodes(node.right);
    }
}
