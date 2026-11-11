/**
 * Alert utility helpers.
 */

/**
 * Stable string hash for the alert-by-symbol index.
 *
 * @param {string} symbol
 * @returns {number}
 */
export function hashSymbol(symbol) {
    let hash = 0;
    for (let i = 0; i < symbol.length; i++) {
        hash = (hash * 31 + symbol.charCodeAt(i)) | 0;
    }
    return Math.abs(hash);
}

/**
 * Pure rule check: has the alert's target been reached?
 *
 * @param {object} alert Alert object.
 * @param {number} price Current price.
 * @returns {boolean}
 */
export function alertIsReached(alert, price) {
    return alert.direction === 'above' ? price >= alert.target : price <= alert.target;
}