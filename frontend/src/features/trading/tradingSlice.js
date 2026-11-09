/**
 * Trading slice — orders as stored by the backend.
 *
 * Orders are loaded over REST, created/cancelled through async thunks, and
 * kept current by `order.update` WebSocket events. Every write goes through
 * `applyOrder`, which ignores a copy that is older than the one in the store
 * (an event and a REST response for the same order can arrive in either
 * order), so duplicates and stale deliveries are harmless.
 */
import { createSlice, createEntityAdapter, createAsyncThunk, createSelector } from '@reduxjs/toolkit';
import { api } from '../../services/api/client';

/** Numeric part of "ORD-123", used as a stable tie-breaker. */
function idNumber(order) {
    return Number(String(order.id).slice(4)) || 0;
}

const orderAdapter = createEntityAdapter({
    selectId: (order) => order.id,
    // Newest first: placement time, then arrival sequence (ids are sequential).
    sortComparer: (a, b) => {
        const byTime = String(b.placedAt).localeCompare(String(a.placedAt));
        return byTime !== 0 ? byTime : idNumber(b) - idNumber(a);
    },
});

/** Insert or update an order unless the stored copy is newer. */
function applyOrder(state, order) {
    // Market-maker liquidity is shown in the order book, not as the user's
    // orders; keeping it out of this slice also stops it growing without bound.
    if (order.source === 'bot') return;
    const existing = state.entities[order.id];
    if (existing && String(existing.updatedAt) > String(order.updatedAt)) return;
    const { trades: _trades, ...plain } = order;
    orderAdapter.upsertOne(state, plain);
}

/** Place an order; resolves with the stored order (and any trades it caused). */
export const submitOrder = createAsyncThunk('trading/submitOrder', async (orderPayload) => {
    return await api.submitOrder(orderPayload);
});

/** Cancel an order; resolves with the cancelled order as stored. */
export const cancelOrderThunk = createAsyncThunk('trading/cancelOrderThunk', async (orderId) => {
    return await api.cancelOrder(orderId);
});

/** Load order history. */
export const fetchOrders = createAsyncThunk('trading/fetchOrders', async () => {
    return await api.getOrders();
});

const initialState = {
    ...orderAdapter.getInitialState(),
    formSymbol: 'AAPL',
    formSide: 'buy',
    formType: 'limit',
    formPrice: '',
    formQuantity: '',
    isSubmitting: false,
    isLoaded: false,
};

const tradingSlice = createSlice({
    name: 'trading',
    initialState,
    reducers: {
        /** Merge a list of orders (initial load / re-sync). */
        setOrders: (state, action) => {
            action.payload.forEach((order) => applyOrder(state, order));
            state.isLoaded = true;
        },
        /** Apply an `order.update` event. */
        orderUpdated: (state, action) => {
            applyOrder(state, action.payload);
        },
        setFormField: (state, action) => {
            const { field, value } = action.payload;
            if (field in initialState && field.startsWith('form')) state[field] = value;
        },
        resetForm: (state) => {
            state.formPrice = '';
            state.formQuantity = '';
        },
    },
    extraReducers: (builder) => {
        builder
            .addCase(submitOrder.pending, (state) => {
                state.isSubmitting = true;
            })
            .addCase(submitOrder.fulfilled, (state, action) => {
                state.isSubmitting = false;
                applyOrder(state, action.payload);
            })
            .addCase(submitOrder.rejected, (state) => {
                state.isSubmitting = false;
            })
            .addCase(cancelOrderThunk.fulfilled, (state, action) => {
                applyOrder(state, action.payload);
            })
            .addCase(fetchOrders.fulfilled, (state, action) => {
                action.payload.forEach((order) => applyOrder(state, order));
                state.isLoaded = true;
            });
    },
});

export const { setOrders, orderUpdated, setFormField, resetForm } = tradingSlice.actions;
export const tradingReducer = tradingSlice.reducer;

const orderSelectors = orderAdapter.getSelectors((state) => state.trading);

/** All orders, newest first. */
export const selectAllOrders = orderSelectors.selectAll;

/** Open orders (pending + partially filled). */
export const selectOpenOrders = createSelector([orderSelectors.selectAll], (orders) =>
    orders.filter((o) => o.status === 'pending' || o.status === 'partially_filled'));

/** Fully filled orders. */
export const selectFilledOrders = createSelector([orderSelectors.selectAll], (orders) =>
    orders.filter((o) => o.status === 'filled'));

/** Cancelled orders (a cancelled order may still have a partial fill). */
export const selectCancelledOrders = createSelector([orderSelectors.selectAll], (orders) =>
    orders.filter((o) => o.status === 'cancelled'));

/** Orders for a specific symbol. */
export const selectOrdersBySymbol = (symbol) => (state) =>
    orderSelectors.selectAll(state).filter((o) => o.symbol === symbol);

/** Order count. */
export const selectOrderCount = orderSelectors.selectTotal;

/** True once the first order load has completed. */
export const selectOrdersLoaded = (state) => state.trading.isLoaded;
