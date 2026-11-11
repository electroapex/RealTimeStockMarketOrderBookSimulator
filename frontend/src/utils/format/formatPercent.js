/**
 * Percent formatter: renders "+1.33%" (null-safe).
 *
 * @param {number|null|undefined} value
 * @returns {string}
 */
const DASH = '—';

export function formatPercent(value) {
    if (value === null || value === undefined || Number.isNaN(Number(value))) return DASH;
    const n = Number(value);
    return `${n >= 0 ? '+' : ''}${n.toFixed(2)}%`;
}