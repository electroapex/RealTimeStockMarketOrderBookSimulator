/**
 * Currency formatter: renders a number as "$1,234.50" (null-safe).
 *
 * @param {number|null|undefined} value
 * @returns {string}
 */
const DASH = '—';

export function formatCurrency(value) {
    if (value === null || value === undefined || Number.isNaN(Number(value))) return DASH;
    return `$${Number(value).toLocaleString(undefined, { minimumFractionDigits: 2, maximumFractionDigits: 2 })}`;
}