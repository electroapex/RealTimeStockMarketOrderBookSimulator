/**
 * Order book helper functions.
 */
import { BinarySearchTree } from '../../../dsa/data-structures/bst/BinarySearchTree.js';

/**
 * Aggregate raw price levels into ordered depth.
 *
 * Duplicate prices are merged and the tree traversal gives sorted output.
 *
 * @param {Array} levels Raw price levels.
 * @param {boolean} descending Sort descending when true.
 * @returns {Array} Ordered levels with cumulative totals.
 */
export function withCumulative(levels, descending) {
    const tree = new BinarySearchTree((level) => level.price);
    for (const level of levels || []) {
        const price = Number(level.price);
        const quantity = Number(level.quantity);
        if (!Number.isFinite(price) || !Number.isFinite(quantity)) continue;
        const existing = tree.search(price);
        if (existing) existing.quantity += quantity;
        else tree.insert({ price, quantity });
    }
    const ordered = tree.inOrder();
    if (descending) ordered.reverse();
    let cumulative = 0;
    return ordered.map((level) => {
        cumulative += level.quantity;
        return { price: level.price, quantity: level.quantity, cumulative };
    });
}