/**
 * Shared display formatters.
 *
 * Every formatter is null-safe: a missing value (no quote yet, no fill yet,
 * unparseable date) renders as an em dash instead of "NaN" or "Invalid Date".
 * Dates arrive from the backend as ISO-8601 UTC strings and are shown in the
 * viewer's local time zone.
 */

const DASH = '—';

/** @param {number|null|undefined} value @returns {string} e.g. "$1,234.50" */
export function formatCurrency(value) {
    if (value === null || value === undefined || Number.isNaN(Number(value))) return DASH;
    return `$${Number(value).toLocaleString(undefined, { minimumFractionDigits: 2, maximumFractionDigits: 2 })}`;
}

/** @param {number|null|undefined} value @returns {string} e.g. "54.23M" */
export function formatCompact(value) {
    if (value === null || value === undefined || Number.isNaN(Number(value))) return DASH;
    const n = Number(value);
    if (n >= 1_000_000) return `${(n / 1_000_000).toFixed(2)}M`;
    if (n >= 1_000) return `${(n / 1_000).toFixed(1)}K`;
    return n.toLocaleString();
}

/** @param {number|null|undefined} value @returns {string} e.g. "+1.33%" */
export function formatPercent(value) {
    if (value === null || value === undefined || Number.isNaN(Number(value))) return DASH;
    const n = Number(value);
    return `${n >= 0 ? '+' : ''}${n.toFixed(2)}%`;
}

/** @param {string|null|undefined} iso ISO-8601 timestamp @returns {Date|null} */
function parseIso(iso) {
    if (!iso) return null;
    const date = new Date(iso);
    return Number.isNaN(date.getTime()) ? null : date;
}

/** @param {string|null|undefined} iso @returns {string} local date and time with seconds */
export function formatDateTime(iso) {
    const date = parseIso(iso);
    if (!date) return DASH;
    return date.toLocaleString([], { dateStyle: 'medium', timeStyle: 'medium' });
}

/** @param {string|null|undefined} iso @returns {string} local time with seconds */
export function formatTime(iso) {
    const date = parseIso(iso);
    if (!date) return DASH;
    return date.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit', second: '2-digit' });
}
