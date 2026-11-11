/**
 * Compact number formatter: renders 54.23M / 1.2K (null-safe).
 *
 * @param {number|null|undefined} value
 * @returns {string}
 */
const DASH = '—';

export function formatCompact(value) {
    if (value === null || value === undefined || Number.isNaN(Number(value))) return DASH;
    const n = Number(value);
    if (n >= 1_000_000) return `${(n / 1_000_000).toFixed(2)}M`;
    if (n >= 1_000) return `${(n / 1_000).toFixed(1)}K`;
    return n.toLocaleString();
}