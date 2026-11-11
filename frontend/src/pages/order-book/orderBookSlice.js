/**
 * Order book slice — depth per instrument.
 *
 * Books are keyed by symbol so an update for one instrument can never
 * overwrite the book another page is showing. REST (`fetchOrderBook`)
 * provides the first snapshot; `orderbook.update` WebSocket events replace
 * it afterwards. Levels arrive best-first and get running cumulative totals.
 */
import { createSlice, createAsyncThunk } from '@reduxjs/toolkit';
import { getOrderBook } from '../../api/orders/orderBook.api';
import { withCumulative } from './utils/orderBookUtils.js';

/** Load one instrument's depth from the backend. */
export const fetchOrderBook = createAsyncThunk('orderBook/fetchOrderBook', async (symbol) => {
    return await getOrderBook(symbol);
});

const EMPTY_BOOK = { asks: [], bids: [], loaded: false };

const orderBookSlice = createSlice({
    name: 'orderBook',
    initialState: { books: {} },
    reducers: {
        /** Replace one symbol's book from an `orderbook.update` payload. */
        setOrderBook: (state, action) => {
            const { symbol, bids, asks } = action.payload;
            state.books[symbol] = { bids: withCumulative(bids, true), asks: withCumulative(asks, false), loaded: true };
        },
    },
    extraReducers: (builder) => {
        builder.addCase(fetchOrderBook.fulfilled, (state, action) => {
            const { symbol, bids, asks } = action.payload;
            state.books[symbol] = { bids: withCumulative(bids, true), asks: withCumulative(asks, false), loaded: true };
        });
    },
});

export const { setOrderBook } = orderBookSlice.actions;
export const orderBookReducer = orderBookSlice.reducer;

/** The book for a symbol (a stable empty book until it has been loaded). */
export const selectOrderBook = (symbol) => (state) => state.orderBook.books[symbol] || EMPTY_BOOK;

/** Best ask (lowest) level or null. */
export const selectBestAsk = (symbol) => (state) => selectOrderBook(symbol)(state).asks[0] || null;

/** Best bid (highest) level or null. */
export const selectBestBid = (symbol) => (state) => selectOrderBook(symbol)(state).bids[0] || null;

/** Spread between best ask and best bid, or null when a side is empty. */
export const selectSpread = (symbol) => (state) => {
    const { asks, bids } = selectOrderBook(symbol)(state);
    return asks.length > 0 && bids.length > 0 ? asks[0].price - bids[0].price : null;
};

/** Mid price (average of best bid and ask), or null when a side is empty. */
export const selectMidPrice = (symbol) => (state) => {
    const { asks, bids } = selectOrderBook(symbol)(state);
    return asks.length > 0 && bids.length > 0 ? (asks[0].price + bids[0].price) / 2 : null;
};

/** Total resting ask quantity. */
export const selectTotalAskVolume = (symbol) => (state) =>
    selectOrderBook(symbol)(state).asks.reduce((sum, l) => sum + l.quantity, 0);

/** Total resting bid quantity. */
export const selectTotalBidVolume = (symbol) => (state) =>
    selectOrderBook(symbol)(state).bids.reduce((sum, l) => sum + l.quantity, 0);

export default orderBookSlice.reducer;
