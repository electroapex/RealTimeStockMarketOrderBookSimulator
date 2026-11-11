/**
 * Trading slice helper functions.
 */

/**
 * Extract the numeric part of an order id (e.g. "ORD-42" -> 42).
 *
 * @param {object} order Order object.
 * @returns {number}
 */
export function idNumber(order) {
    return Number(String(order.id).slice(4)) || 0;
}

/**
 * Apply an incoming order to state, skipping bot orders and stale updates.
 *
 * @param {object} state Immer draft state.
 * @param {object} order Incoming order.
 */
export function applyOrder(state, order, orderAdapter) {
    if (order.source === 'bot') return;
    const existing = state.entities[order.id];
    if (existing && String(existing.updatedAt) > String(order.updatedAt)) return;
    const { trades: _trades, ...plain } = order;
    orderAdapter.upsertOne(state, plain);
}