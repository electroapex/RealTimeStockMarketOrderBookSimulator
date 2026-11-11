/**
 * Alerts persistence — browser-local storage helpers.
 *
 * Alerts are saved in localStorage (there are no user accounts, so nothing
 * is stored on the server). Storage may be unavailable (private mode).
 */
const STORAGE_KEY = 'orderbook.priceAlerts.v1';

/**
 * Load persisted alerts from localStorage.
 *
 * @returns {Array} Parsed alerts, or an empty array when missing/invalid.
 */
export function loadAlerts() {
    try {
        const parsed = JSON.parse(localStorage.getItem(STORAGE_KEY) || '[]');
        return Array.isArray(parsed) ? parsed : [];
    } catch {
        return [];
    }
}

/**
 * Persist alerts to localStorage.
 *
 * @param {Array} alerts Alerts to store.
 */
export function persistAlerts(alerts) {
    try { localStorage.setItem(STORAGE_KEY, JSON.stringify(alerts)); } catch { /* storage unavailable */ }
}

export { STORAGE_KEY };