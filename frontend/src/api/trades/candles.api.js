/**
 * Candles API module.
 *
 * OHLCV candles aggregated from executed trades.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch OHLCV candles built from executed trades for a symbol.
 *
 * @param {string} symbol Instrument symbol.
 * @param {number} [intervalSeconds=60] Bucket size in seconds.
 * @returns {Promise<*>} Candles payload.
 */
export async function getCandles(symbol, intervalSeconds = 60) {
    return request(`/trades/candles?symbol=${encodeURIComponent(symbol)}&interval=${intervalSeconds}`);
}