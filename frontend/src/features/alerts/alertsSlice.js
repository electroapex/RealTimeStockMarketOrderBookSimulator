/**
 * Price alerts — client-side rules "notify me when SYMBOL goes above/below X".
 *
 * Alerts are evaluated against every `market.price_update` the WebSocket
 * delivers and are saved in this browser's localStorage (there are no user
 * accounts, so nothing is stored on the server). A fired alert is marked
 * triggered once and raises a notification.
 */
import { createSlice, createSelector } from '@reduxjs/toolkit';
import { HashTable } from '../../dsa/data-structures/hash-table/HashTable.js';

const STORAGE_KEY = 'orderbook.priceAlerts.v1';

function load() {
    try {
        const parsed = JSON.parse(localStorage.getItem(STORAGE_KEY) || '[]');
        return Array.isArray(parsed) ? parsed : [];
    } catch {
        return [];
    }
}

export function persistAlerts(alerts) {
    try { localStorage.setItem(STORAGE_KEY, JSON.stringify(alerts)); } catch { /* storage unavailable */ }
}

const alertsSlice = createSlice({
    name: 'alerts',
    initialState: { items: load() },
    reducers: {
        addAlert: (state, action) => { state.items.unshift(action.payload); },
        removeAlert: (state, action) => { state.items = state.items.filter((a) => a.id !== action.payload); },
        rearmAlert: (state, action) => {
            const alert = state.items.find((a) => a.id === action.payload);
            if (alert) { alert.triggeredAt = null; }
        },
        alertTriggered: (state, action) => {
            const alert = state.items.find((a) => a.id === action.payload.id);
            if (alert && !alert.triggeredAt) { alert.triggeredAt = action.payload.at; alert.triggeredPrice = action.payload.price; }
        },
    },
});

export const { addAlert, removeAlert, rearmAlert, alertTriggered } = alertsSlice.actions;
export const alertsReducer = alertsSlice.reducer;
export const selectAlerts = (state) => state.alerts.items;

/** Stable string hash for the alert-by-symbol index. */
function hashSymbol(symbol) {
    let hash = 0;
    for (let i = 0; i < symbol.length; i++) {
        hash = (hash * 31 + symbol.charCodeAt(i)) | 0;
    }
    return Math.abs(hash);
}

/**
 * Alerts indexed by symbol. Every price tick asks for one symbol's alerts;
 * a hash table turns that from an O(n) scan into an O(1) average lookup.
 * Memoised on the alert list, so the index is rebuilt only when alerts change.
 */
export const selectAlertsIndex = createSelector([selectAlerts], (alerts) => {
    const index = new HashTable(hashSymbol, 64);
    for (const alert of alerts) {
        const existing = index.get(alert.symbol);
        if (existing) existing.push(alert);
        else index.set(alert.symbol, [alert]);
    }
    return index;
});

/** Pure rule check, exported for tests. */
export function alertIsReached(alert, price) {
    return alert.direction === 'above' ? price >= alert.target : price <= alert.target;
}
