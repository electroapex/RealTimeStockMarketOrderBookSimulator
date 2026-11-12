/**
 * Portfolio API module.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch the portfolio (executed activity) summary.
 *
 * @returns {Promise<*>} Portfolio payload.
 */
export async function getPortfolio() {
    return request('/portfolio');
}

/**
 * Fetch the portfolio account snapshot.
 *
 * @param {string} [displayCurrency] Optional display currency.
 * @returns {Promise<*>} Portfolio account payload.
 */
export async function getPortfolioAccount(displayCurrency) {
    const qs = displayCurrency ? `?display=${encodeURIComponent(displayCurrency)}` : '';
    return request(`/portfolio/account${qs}`);
}

/**
 * Fetch realized-P&L events (sells only) and their summary.
 *
 * @param {number} [limit] Maximum number of entries (backend caps at 1000).
 * @returns {Promise<*>} `{ entries, summary }` payload.
 */
export async function getPnlHistory(limit = 200) {
    return request(`/portfolio/pnl-history?limit=${encodeURIComponent(limit)}`);
}