/**
 * Base API client — shared HTTP infrastructure only.
 *
 * This module owns the base URL, the common `request()` helper (fetch
 * execution, JSON parsing, network/HTTP/backend error handling and
 * `{ success, data }` envelope unwrapping) and any genuinely shared request
 * configuration. It must NOT contain page- or feature-specific API functions;
 * those live in their own feature modules under `api/`.
 */

const BASE_URL = '/api';

/**
 * Perform a request against the backend and unwrap the `{ success, data }`
 * envelope. Throws an `Error` whose message is the backend's `error` text
 * when available.
 *
 * @param {string} path Path below /api.
 * @param {RequestInit} [options] fetch options.
 * @returns {Promise<*>} The `data` field of the response (or the raw body).
 */
export async function request(path, options = {}) {
    let response;
    try {
        response = await fetch(`${BASE_URL}${path}`, options);
    } catch {
        throw new Error('Cannot reach the backend. Is the server running?');
    }
    const body = await response.json().catch(() => ({}));
    if (!response.ok || body.success === false) {
        throw new Error(body.error || `API error: ${response.status}`);
    }
    return body.data !== undefined ? body.data : body;
}

export { BASE_URL };