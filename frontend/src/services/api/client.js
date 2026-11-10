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

/** Aggregated historical candles for one symbol (historical mode only). */
export async function getHistoricalCandles(symbol, timeframe = '1m', fromMs = 0, toMs = 0, limit = 500) {
    const params = new URLSearchParams({ timeframe, limit: String(limit) });
    if (fromMs > 0) params.set('from', String(fromMs));
    if (toMs > 0) params.set('to', String(toMs));
    return request(`/market/history/${encodeURIComponent(symbol)}?${params.toString()}`);
}

/** Replay status. */
export async function getReplayStatus() {
    return request('/replay/status');
}
export async function startReplay() {
    return request('/replay/start', { method: 'POST' });
}
export async function pauseReplay() {
    return request('/replay/pause', { method: 'POST' });
}
export async function resumeReplay() {
    return request('/replay/resume', { method: 'POST' });
}
export async function stopReplay() {
    return request('/replay/stop', { method: 'POST' });
}
export async function restartReplay() {
    return request('/replay/restart', { method: 'POST' });
}
export async function setReplaySpeed(speed) {
    return request('/replay/speed', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ speed }) });
}
export async function seekReplay(timestampMs) {
    return request('/replay/seek', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ timestampMs }) });
}

export async function getPortfolio() {
    return request('/portfolio');
}

export async function getPortfolioAccount(displayCurrency) {
    const qs = displayCurrency ? `?display=${encodeURIComponent(displayCurrency)}` : '';
    return request(`/portfolio/account${qs}`);
}

export async function addDemoFunds(amount) {
    return request('/portfolio/funds', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ amount }),
    });
}

export async function getFxRates(base = 'USD') {
    return request(`/fx/rates?base=${encodeURIComponent(base)}`);
}

/** OHLCV candles built from executed trades. */
export async function getCandles(symbol, intervalSeconds = 60) {
    return request(`/trades/candles?symbol=${encodeURIComponent(symbol)}&interval=${intervalSeconds}`);
}

export async function getNotifications(params = {}) {
    const qs = new URLSearchParams();
    if (params.category) qs.set('category', params.category);
    if (params.unread) qs.set('unread', '1');
    if (params.limit) qs.set('limit', params.limit);
    if (params.offset) qs.set('offset', params.offset);
    const q = qs.toString();
    return request(`/notifications${q ? '?' + q : ''}`);
}

export async function markNotificationRead(id) {
    return request(`/notifications/${id}/read`, { method: 'POST' });
}

export async function markAllNotificationsRead() {
    return request('/notifications/read-all', { method: 'POST' });
}

export async function deleteNotification(id) {
    return request(`/notifications/${id}`, { method: 'DELETE' });
}

export async function clearAllNotifications() {
    return request('/notifications/clear', { method: 'POST' });
}

export async function getPriceAlerts() {
    return request('/price-alerts');
}

export async function createPriceAlert(symbol, targetPrice, direction) {
    return request('/price-alerts', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ symbol, targetPrice, direction }),
    });
}

export async function deletePriceAlert(id) {
    return request(`/price-alerts/${id}`, { method: 'DELETE' });
}

export const api = {
    getCandles,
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
    getHistoricalCandles,
    getReplayStatus,
    startReplay,
    pauseReplay,
    resumeReplay,
    stopReplay,
    restartReplay,
    setReplaySpeed,
    seekReplay,
    getPortfolio,
    getPortfolioAccount,
    addDemoFunds,
    getFxRates,
    getNotifications,
    markNotificationRead,
    markAllNotificationsRead,
    deleteNotification,
    clearAllNotifications,
    getPriceAlerts,
    createPriceAlert,
    deletePriceAlert,
};
