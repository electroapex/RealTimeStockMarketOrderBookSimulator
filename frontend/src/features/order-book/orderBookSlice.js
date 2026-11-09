/**
 * Order book slice — depth per instrument.
 *
 * Books are keyed by symbol so an update for one instrument can never
 * overwrite the book another page is showing. REST (`fetchOrderBook`)
 * provides the first snapshot; `orderbook.update` WebSocket events replace
 * it afterwards. Levels arrive best-first and get running cumulative totals.
 */
import { createSlice, createAsyncThunk } from '@reduxjs/toolkit';
import { BinarySearchTree } from '../../dsa/data-structures/bst/BinarySearchTree.js';
import { api } from '../../services/api/client';

/**
 * Aggregate raw price levels into ordered depth using a BST keyed by price.
 * Duplicate prices are merged, so the frontend never depends on the backend
 * having pre-aggregated a level, and the tree traversal gives sorted output.
 */
function withCumulative(levels, descending) {
    const tree = new BinarySearchTree((level) => level.price);
    for (const level of levels || []) {
        const price = Number(level.price);
        const quantity = Number(level.quantity);
        if (!Number.isFinite(price) || !Number.isFinite(quantity)) continue;
        const existing = tree.search(price);
        if (existing) existing.quantity += quantity;
        else tree.insert({ price, quantity });
    }
    const ordered = tree.inOrder();
    if (descending) ordered.reverse();
    let cumulative = 0;
    return ordered.map((level) => {
        cumulative += level.quantity;
        return { price: level.price, quantity: level.quantity, cumulative };
    });
}

/** Load one instrument's depth from the backend. */
export const fetchOrderBook = createAsyncThunk('orderBook/fetchOrderBook', async (symbol) => {
    return await api.getOrderBook(symbol);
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
