/**
 * Health API module.
 *
 * Backend liveness/health endpoint.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch the backend health status.
 *
 * @returns {Promise<*>} Health payload from `/api/health`.
 */
export async function getHealth() {
    return request('/health');
}