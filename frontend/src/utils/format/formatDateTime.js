/**
 * Date-time formatter: renders a local date+time with seconds (null-safe).
 *
 * Dates arrive from the backend as ISO-8601 UTC strings.
 *
 * @param {string|null|undefined} iso ISO-8601 timestamp.
 * @returns {string}
 */
import { parseIso } from './parseIso.js';

const DASH = '—';

export function formatDateTime(iso) {
    const date = parseIso(iso);
    if (!date) return DASH;
    return date.toLocaleString([], { dateStyle: 'medium', timeStyle: 'medium' });
}