/**
 * Centralized API client for backend communication.
 *
 * REST is the source for initial loads and request/response actions; the
 * WebSocket service (services/websocket/socket.js) delivers later changes.
 */
const BASE_URL = '/api';

/**
 * Perform a request and unwrap the `{ success, data }` envelope.
 * Throws an Error whose message is the backend's `error` text when available.
 *
 * @param {string} path Path below /api.
 * @param {RequestInit} [options] fetch options.
 * @returns {Promise<*>} The `data` field of the response.
 */
async function request(path, options = {}) {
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

export async function getHealth() {
    return request('/health');
}

export async function getOrderBook(symbol) {
    return request(`/orderbook/${encodeURIComponent(symbol)}`);
}

export async function getOrders() {
    return request('/orders');
}

export async function getOpenOrders() {
    return request('/orders/open');
}

export async function getCompletedOrders() {
    return request('/orders/completed');
}

export async function getOrder(id) {
    return request(`/orders/${encodeURIComponent(id)}`);
}

export async function submitOrderApi(payload) {
    return request('/orders', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(payload),
    });
}

export async function cancelOrderApi(id) {
    return request(`/orders/${encodeURIComponent(id)}`, { method: 'DELETE' });
}

export async function getTrades(symbol) {
    const qs = symbol ? `?symbol=${encodeURIComponent(symbol)}` : '';
    return request(`/trades${qs}`);
}

/** Instrument metadata + latest quotes + data-source status. */
export async function getInstruments() {
    return request('/market/instruments');
}

export async function getMarketStatus() {
    return request('/market/status');
}

export async function getMarketPrice(symbol) {
    return request(`/market/price/${encodeURIComponent(symbol)}`);
}

/** Recent quote history, oldest first, for the price chart. */
export async function getPriceHistory(symbol, limit = 3000) {
    return request(`/market/history/${encodeURIComponent(symbol)}?limit=${limit}`);
}

export async function getPortfolio() {
    return request('/portfolio');
}

/** OHLCV candles built from executed trades. */
export async function getCandles(symbol, intervalSeconds = 60) {
    return request(`/trades/candles?symbol=${encodeURIComponent(symbol)}&interval=${intervalSeconds}`);
}

export async function getSimulationStatus() {
    return request('/simulation/status');
}

export async function startSimulation(intervalMs) {
    return request('/simulation/start', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ intervalMs }),
    });
}

export async function stopSimulation() {
    return request('/simulation/stop', { method: 'POST' });
}

export const api = {
    getCandles,
    getSimulationStatus,
    startSimulation,
    stopSimulation,
    getHealth,
    getOrderBook,
    getOrders,
    getOpenOrders,
    getCompletedOrders,
    getOrder,
    submitOrder: submitOrderApi,
    cancelOrder: cancelOrderApi,
    getTrades,
    getInstruments,
    getMarketStatus,
    getMarketPrice,
    getPriceHistory,
    getPortfolio,
};
