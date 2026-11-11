/**
 * Price history API module.
 *
 * Recent quote history and aggregated historical candles.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch recent quote history for a symbol (oldest first).
 *
 * @param {string} symbol Instrument symbol.
 * @param {number} [limit=3000] Maximum number of points.
 * @returns {Promise<*>} Price history payload.
 */
export async function getPriceHistory(symbol, limit = 3000) {
    return request(`/market/history/${encodeURIComponent(symbol)}?limit=${limit}`);
}

/**
 * Fetch aggregated historical candles for a symbol (historical mode only).
 *
 * @param {string} symbol Instrument symbol.
 * @param {string} [timeframe='1m'] Candle timeframe.
 * @param {number} [fromMs=0] Range start (epoch ms).
 * @param {number} [toMs=0] Range end (epoch ms).
 * @param {number} [limit=500] Maximum number of candles.
 * @returns {Promise<*>} Historical candles payload.
 */
export async function getHistoricalCandles(symbol, timeframe = '1m', fromMs = 0, toMs = 0, limit = 500) {
    const params = new URLSearchParams({ timeframe, limit: String(limit) });
    if (fromMs > 0) params.set('from', String(fromMs));
    if (toMs > 0) params.set('to', String(toMs));
    return request(`/market/history/${encodeURIComponent(symbol)}?${params.toString()}`);
}