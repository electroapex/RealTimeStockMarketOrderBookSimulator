/**
 * Funds API module.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Add demo funds to the account.
 *
 * @param {number} amount Amount to add.
 * @returns {Promise<*>} Result payload.
 */
export async function addDemoFunds(amount) {
    return request('/portfolio/funds', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ amount }),
    });
}