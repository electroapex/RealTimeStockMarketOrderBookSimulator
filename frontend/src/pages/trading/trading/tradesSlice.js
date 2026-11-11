/**
 * Trades slice — executed trades as stored by the backend.
 *
 * Loaded over REST and extended by `trade.executed` WebSocket events.
 * Trades are keyed by id, so receiving the same trade twice (REST response
 * plus event, or an event after a re-sync) never duplicates it.
 */
import { createSlice, createEntityAdapter, createSelector } from '@reduxjs/toolkit';

const tradeAdapter = createEntityAdapter({
    selectId: (trade) => trade.id,
    // Newest first; ids are sequential ("TRD-12") so they break timestamp ties.
    sortComparer: (a, b) => {
        const byTime = String(b.executedAt).localeCompare(String(a.executedAt));
        return byTime !== 0 ? byTime : (Number(b.id.slice(4)) || 0) - (Number(a.id.slice(4)) || 0);
    },
});

const tradesSlice = createSlice({
    name: 'trades',
    initialState: { ...tradeAdapter.getInitialState(), isLoaded: false },
    reducers: {
        /** Merge a list of trades (initial load / re-sync). */
        setTrades: (state, action) => {
            tradeAdapter.upsertMany(state, action.payload);
            state.isLoaded = true;
        },
        /** Apply a `trade.executed` event. */
        tradeExecuted: tradeAdapter.upsertOne,
    },
});

export const { setTrades, tradeExecuted } = tradesSlice.actions;
export const tradesReducer = tradesSlice.reducer;

const tradeSelectors = tradeAdapter.getSelectors((state) => state.trades);

/** All trades, newest first. */
export const selectAllTrades = tradeSelectors.selectAll;

/** True once the first trade load has completed. */
export const selectTradesLoaded = (state) => state.trades.isLoaded;

/** The most recent `count` trades. */
export const selectRecentTrades = (count) =>
    createSelector([tradeSelectors.selectAll], (trades) => trades.slice(0, count));

/** Trades for one instrument, newest first. */
export const selectTradesBySymbol = (symbol) =>
    createSelector([tradeSelectors.selectAll], (trades) => trades.filter((t) => t.symbol === symbol));

export default tradesSlice.reducer;
