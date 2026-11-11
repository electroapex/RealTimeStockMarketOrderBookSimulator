/**
 * Time formatter: renders a local time with seconds (null-safe).
 *
 * Dates arrive from the backend as ISO-8601 UTC strings.
 *
 * @param {string|null|undefined} iso ISO-8601 timestamp.
 * @returns {string}
 */
import { parseIso } from './parseIso.js';

const DASH = '—';

export function formatTime(iso) {
    const date = parseIso(iso);
    if (!date) return DASH;
    return date.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit', second: '2-digit' });
}