/**
 * Market-data mode slice — what the data on screen actually is.
 *
 * `status` mirrors GET /api/market/status: "live" (external provider) or
 * "simulated" (deterministic simulation). The UI uses it to label every
 * price display, so simulated numbers are never shown as live exchange data.
 * `backendOnline` / `database` come from the periodic /api/health check.
 */
import { createSlice } from '@reduxjs/toolkit';

const marketDataModeSlice = createSlice({
    name: 'marketDataMode',
    initialState: {
        backendOnline: null,
        database: null,
        status: null,
    },
    reducers: {
        setBackendHealth: (state, action) => {
            state.backendOnline = action.payload.online;
            state.database = action.payload.database ?? null;
        },
        setMarketStatus: (state, action) => {
            state.status = action.payload;
        },
    },
});

export const { setBackendHealth, setMarketStatus } = marketDataModeSlice.actions;
export const marketDataModeReducer = marketDataModeSlice.reducer;

/** Short label for the current data source, e.g. "Simulated data". */
export const selectDataSourceLabel = (state) => {
    const { backendOnline, status } = state.marketDataMode;
    if (backendOnline === false) return 'Backend offline';
    if (!status) return 'Connecting…';
    if (status.mode === 'historical') return status.stale ? 'Historical data (stale)' : 'Historical replay';
    if (status.mode === 'live') return status.stale ? 'Live data (stale)' : 'Live data';
    return 'Simulated data';
};
