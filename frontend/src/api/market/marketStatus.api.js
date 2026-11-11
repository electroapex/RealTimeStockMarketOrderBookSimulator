/**
 * Market status API module.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch the market status (mode, health, etc.).
 *
 * @returns {Promise<*>} Market status payload.
 */
export async function getMarketStatus() {
    return request('/market/status');
}