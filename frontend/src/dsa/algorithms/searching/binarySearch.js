/**
 * Binary search on a sorted array.
 *
 * Used by features/markets/marketSlice.js (selectStockBySymbol) for O(log n)
 * symbol lookup after the instrument list has been sorted by symbol.
 *
 * @param {Array} items Sorted array.
 * @param {Function} keyFn Function extracting the key.
 * @param {*} target Target key.
 * @returns {number} Index or -1.
 */
export function binarySearch(items, keyFn, target) {
    let low = 0;
    let high = items.length - 1;
    while (low <= high) {
        const mid = Math.floor((low + high) / 2);
        const key = keyFn(items[mid]);
        if (key === target) return mid;
        if (key < target) low = mid + 1;
        else high = mid - 1;
    }
    return -1;
}
