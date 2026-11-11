/**
 * Price alerts slice — client-side rules "notify me when SYMBOL goes above/below X".
 *
 * Alerts are evaluated against every `market.price_update` the WebSocket
 * delivers. Persistence lives in `alertsStorage.js`.
 */
import { createSlice } from '@reduxjs/toolkit';
import { loadAlerts } from './utils/alertsStorage.js';

// 1. Initial State
const initialState = { items: loadAlerts() };

// 2. Selectors live in alertsSelectors.js

// 3. Slice
const alertsSlice = createSlice({
    name: 'alerts',
    initialState,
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

// 4. Export Actions
export const { addAlert, removeAlert, rearmAlert, alertTriggered } = alertsSlice.actions;

// 5. Export Reducer
export const alertsReducer = alertsSlice.reducer;
export default alertsSlice.reducer;