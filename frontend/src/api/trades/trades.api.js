/**
 * Trades API module.
 *
 * Executed trades.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch trades, optionally filtered by symbol.
 *
 * @param {string} [symbol] Optional symbol filter.
 * @returns {Promise<*>} List of trades.
 */
export async function getTrades(symbol) {
    const qs = symbol ? `?symbol=${encodeURIComponent(symbol)}` : '';
    return request(`/trades${qs}`);
}