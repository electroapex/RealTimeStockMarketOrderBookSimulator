/**
 * Price alerts API module.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch all price alerts.
 *
 * @returns {Promise<*>} Price alerts payload.
 */
export async function getPriceAlerts() {
    return request('/price-alerts');
}

/**
 * Create a new price alert.
 *
 * @param {string} symbol Instrument symbol.
 * @param {number} targetPrice Target price.
 * @param {string} direction 'above' or 'below'.
 * @returns {Promise<*>} Created alert payload.
 */
export async function createPriceAlert(symbol, targetPrice, direction) {
    return request('/price-alerts', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ symbol, targetPrice, direction }),
    });
}

/**
 * Delete a price alert.
 *
 * @param {string|number} id Alert id.
 * @returns {Promise<*>} Result payload.
 */
export async function deletePriceAlert(id) {
    return request(`/price-alerts/${id}`, { method: 'DELETE' });
}