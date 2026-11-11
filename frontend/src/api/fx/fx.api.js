/**
 * FX API module.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch FX rates for a base currency.
 *
 * @param {string} [base='USD'] Base currency.
 * @returns {Promise<*>} FX rates payload.
 */
export async function getFxRates(base = 'USD') {
    return request(`/fx/rates?base=${encodeURIComponent(base)}`);
}