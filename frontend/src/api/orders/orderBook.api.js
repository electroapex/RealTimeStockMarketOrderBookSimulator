/**
 * Order book API module.
 *
 * Snapshot of the order book (bids/asks) for a single symbol.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch the order book snapshot for a symbol.
 *
 * @param {string} symbol Instrument symbol.
 * @returns {Promise<*>} Order book payload.
 */
export async function getOrderBook(symbol) {
    return request(`/orderbook/${encodeURIComponent(symbol)}`);
}