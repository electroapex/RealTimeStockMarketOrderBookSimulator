/**
 * Market slice — instruments and their latest quotes.
 *
 * Instruments come from GET /api/market/instruments and are kept current by
 * `market.price_update` WebSocket events. A quote the backend does not have
 * yet has `price === null`; selectors that rank instruments skip those.
 * `history` keeps the recent quote series used by the price chart. It is
 * seeded from GET /api/market/history (simulated mode has a deterministic
 * prefill; live mode only has observations actually received) and then
 * extended by live quotes.
 */
import { createSlice, createEntityAdapter, createAsyncThunk, createSelector } from '@reduxjs/toolkit';
import { Heap } from '../../dsa/data-structures/heap/Heap.js';
import { binarySearch } from '../../dsa/algorithms/searching/binarySearch.js';
import { api } from '../../services/api/client';

const marketAdapter = createEntityAdapter({
    selectId: (stock) => stock.symbol,
    sortComparer: (a, b) => a.symbol.localeCompare(b.symbol),
});

const MAX_HISTORY = 3000;

const initialState = {
    ...marketAdapter.getInitialState(),
    selectedSymbol: 'AAPL',
    searchQuery: '',
    isLoaded: false,
    history: {},
};

/** Load the backend's recent quote history for one symbol. */
export const fetchPriceHistory = createAsyncThunk('market/fetchPriceHistory', async (symbol) => {
    const data = await api.getPriceHistory(symbol);
    return { symbol, points: Array.isArray(data?.points) ? data.points : [] };
});

/** Merge backend points into the locally observed series, oldest first. */
function mergeHistory(state, symbol, points) {
    if (!Array.isArray(points) || points.length === 0) return;
    const receivedAt = Date.now();
    const byTime = new Map();
    for (const point of state.history[symbol] || []) byTime.set(point.time, point);
    for (const point of points) {
        const time = Number(point.timeMs ?? point.time);
        const price = Number(point.price);
        if (!Number.isFinite(time) || !Number.isFinite(price)) continue;
        byTime.set(time, { time, quoteTime: point.time, price, receivedAt });
    }
    state.history[symbol] = [...byTime.values()].sort((a, b) => a.time - b.time).slice(-MAX_HISTORY);
}

/** Append a tick to the history series. Always appends so every price
     * movement (even a single cent) is visible on the chart. */
    function pushHistory(state, symbol, price, quoteTime, receivedAt) {
        if (price === null || price === undefined) return;
        const now = receivedAt || Date.now();
        const points = state.history[symbol] || (state.history[symbol] = []);
        const last = points[points.length - 1];
        // Drop only exact duplicates (same price AND same provider time).
        if (last && last.price === price && last.quoteTime === quoteTime) return;
        const newPoints = [...points, { time: now, quoteTime, price, receivedAt: now }];
        if (newPoints.length > MAX_HISTORY) newPoints.shift();
        state.history[symbol] = newPoints;
    }

const marketSlice = createSlice({
    name: 'market',
    initialState,
    reducers: {
        /** Replace the instrument table (REST load or re-sync after reconnect). */
        setStocks: (state, action) => {
            marketAdapter.setAll(state, action.payload);
            action.payload.forEach((s) => pushHistory(state, s.symbol, s.price, s.quoteTime, s.receivedAt));
            state.isLoaded = true;
        },
        upsertStock: marketAdapter.upsertOne,
        selectSymbol: (state, action) => {
            state.selectedSymbol = action.payload;
        },
        setSearchQuery: (state, action) => {
            state.searchQuery = action.payload;
        },
        /** Apply a `market.price_update` event to an already-known instrument. */
        applyPriceUpdate: (state, action) => {
            const quote = action.payload;
            const entity = state.entities[quote.symbol];
            if (!entity || quote.price === undefined) return;
            Object.assign(entity, quote);
            pushHistory(state, quote.symbol, quote.price, quote.quoteTime, quote.receivedAt);
        },
    },
    extraReducers: (builder) => {
        builder.addCase(fetchPriceHistory.fulfilled, (state, action) => {
            const { symbol, points } = action.payload;
            mergeHistory(state, symbol, points);
        });
    },
});

export const { setStocks, upsertStock, selectSymbol, setSearchQuery, applyPriceUpdate } = marketSlice.actions;
export const marketReducer = marketSlice.reducer;

const marketSelectors = marketAdapter.getSelectors((state) => state.market);

/** All stocks sorted by symbol. */
export const selectAllStocks = marketSelectors.selectAll;

/** Stock count. */
export const selectStockCount = marketSelectors.selectTotal;

/** True once the first instrument load has completed. */
export const selectMarketLoaded = (state) => state.market.isLoaded;

/** Select a stock by symbol (binary search over the symbol-sorted list). */
export const selectStockBySymbol = (symbol) => (state) => {
    const stocks = marketSelectors.selectAll(state);
    const idx = binarySearch(stocks, (s) => s.symbol, symbol);
    return idx >= 0 ? stocks[idx] : undefined;
};

/** Currently selected symbol. */
export const selectSelectedSymbol = (state) => state.market.selectedSymbol;

/** Currently selected stock object. */
export const selectSelectedStock = (state) => marketSelectors.selectById(state, state.market.selectedSymbol);

/** Quote history for one symbol, oldest first (up to the 48-hour window). */
const EMPTY_HISTORY = [];
export const selectPriceHistory = (symbol) => (state) => state.market.history[symbol] || EMPTY_HISTORY;

/** Stocks filtered by search query. */
export const selectFilteredStocks = createSelector(
    [marketSelectors.selectAll, (state) => state.market.searchQuery],
    (stocks, searchQuery) => {
        const query = searchQuery.toLowerCase();
        if (!query) return stocks;
        return stocks.filter((s) => s.symbol.toLowerCase().includes(query) || s.name.toLowerCase().includes(query));
    }
);

/**
 * Top five instruments by a numeric field using a Heap. The Heap comparator
 * must return a number (negative = a comes first); instruments without a
 * quote yet are skipped.
 */
function topFive(stocks, field, descending) {
    const heap = new Heap((a, b) => (descending ? b[field] - a[field] : a[field] - b[field]));
    stocks.filter((s) => s.price !== null && s.price !== undefined).forEach((s) => heap.insert(s));
    const result = [];
    for (let i = 0; i < 5 && heap.size > 0; i++) result.push(heap.remove());
    return result;
}

/** Top gainers: changePercent descending. */
export const selectTopGainers = createSelector([marketSelectors.selectAll], (stocks) =>
    topFive(stocks, 'changePercent', true));

/** Top losers: changePercent ascending. */
export const selectTopLosers = createSelector([marketSelectors.selectAll], (stocks) =>
    topFive(stocks, 'changePercent', false));

/** Most active by volume executed in the simulator today. */
export const selectMostActive = createSelector([marketSelectors.selectAll], (stocks) =>
    topFive(stocks, 'volume', true));
