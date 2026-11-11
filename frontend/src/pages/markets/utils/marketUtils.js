/**
 * Market slice helper functions.
 */
import { Heap } from '../../../dsa/data-structures/heap/Heap.js';

/**
 * Top N instruments by a numeric field using a Heap.
 *
 * @param {Array} stocks Instruments.
 * @param {string} field Numeric field name.
 * @param {boolean} descending Sort descending when true.
 * @param {number} [n=5] How many to return.
 * @returns {Array}
 */
export function topFive(stocks, field, descending, n = 5) {
    const heap = new Heap((a, b) => (descending ? b[field] - a[field] : a[field] - b[field]));
    stocks.filter((s) => s.price !== null && s.price !== undefined).forEach((s) => heap.insert(s));
    const result = [];
    for (let i = 0; i < n && heap.size > 0; i++) result.push(heap.remove());
    return result;
}