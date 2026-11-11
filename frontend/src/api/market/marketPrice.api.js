/**
 * Market price API module.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch the latest market price for a symbol.
 *
 * @param {string} symbol Instrument symbol.
 * @returns {Promise<*>} Price payload.
 */
export async function getMarketPrice(symbol) {
    return request(`/market/price/${encodeURIComponent(symbol)}`);
}