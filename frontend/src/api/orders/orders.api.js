/**
 * Orders API module.
 *
 * Listing, fetching, submitting and cancelling orders.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch all orders.
 *
 * @returns {Promise<*>} List of orders.
 */
export async function getOrders() {
    return request('/orders');
}

/**
 * Fetch open orders only.
 *
 * @returns {Promise<*>} List of open orders.
 */
export async function getOpenOrders() {
    return request('/orders/open');
}

/**
 * Fetch completed orders only.
 *
 * @returns {Promise<*>} List of completed orders.
 */
export async function getCompletedOrders() {
    return request('/orders/completed');
}

/**
 * Fetch a single order by id.
 *
 * @param {string} id Order id.
 * @returns {Promise<*>} Order payload.
 */
export async function getOrder(id) {
    return request(`/orders/${encodeURIComponent(id)}`);
}

/**
 * Submit a new order.
 *
 * @param {object} payload Order payload (symbol, side, type, quantity, ...).
 * @returns {Promise<*>} Created order payload.
 */
export async function submitOrder(payload) {
    return request('/orders', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(payload),
    });
}

/**
 * Cancel an open order by id.
 *
 * @param {string} id Order id.
 * @returns {Promise<*>} Cancellation result.
 */
export async function cancelOrder(id) {
    return request(`/orders/${encodeURIComponent(id)}`, { method: 'DELETE' });
}