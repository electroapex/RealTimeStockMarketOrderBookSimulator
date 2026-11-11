/**
 * Instruments API module.
 *
 * Instrument metadata plus latest quotes and data-source status.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch instrument metadata, latest quotes and data-source status.
 *
 * @returns {Promise<*>} Instruments payload.
 */
export async function getInstruments() {
    return request('/market/instruments');
}