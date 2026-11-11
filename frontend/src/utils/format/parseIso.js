/**
 * Parse an ISO-8601 string into a Date, or null when missing/invalid.
 *
 * Shared by the date/time formatters.
 *
 * @param {string|null|undefined} iso ISO-8601 timestamp.
 * @returns {Date|null}
 */
export function parseIso(iso) {
    if (!iso) return null;
    const date = new Date(iso);
    return Number.isNaN(date.getTime()) ? null : date;
}