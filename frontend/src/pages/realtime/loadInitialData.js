/**
 * Initial data load / re-sync over REST.
 *
 * Runs at start-up (independent of the WebSocket, retried until it succeeds) and again after every WebSocket (re)connect, so a
 * client that missed events while disconnected is brought back in line with
 * the backend. REST owns the snapshot; WebSocket events own the changes after it.
 */
import { createAsyncThunk } from '@reduxjs/toolkit';
import { getInstruments } from '../../api/market/instruments.api';
import { getOrders } from '../../api/orders/orders.api';
import { getTrades } from '../../api/trades/trades.api';
import { setStocks } from '../markets/marketSlice';
import { setMarketStatus } from '../market-data/marketDataModeSlice';
import { fetchNotifications } from '../notifications/notificationsSlice';
import { setOrders } from '../trading/trading/tradingSlice';
import { setTrades } from '../trading/trading/tradesSlice';
import { fetchOrderBook } from '../order-book/orderBookSlice';
import { markSynced } from './realtimeSlice';

export const loadInitialData = createAsyncThunk('realtime/loadInitialData', async (_, { dispatch, getState }) => {
    const [market, orders, trades] = await Promise.all([getInstruments(), getOrders(), getTrades()]);
    dispatch(fetchNotifications());
    // Tolerate a plain array of instruments as well as { status, instruments }.
    const instruments = Array.isArray(market) ? market : market?.instruments;
    if (!Array.isArray(instruments)) throw new Error('The backend returned an unexpected market-data response.');
    const stamped = instruments.map((i) => ({ ...i, receivedAt: Date.now() }));
    if (market.status) dispatch(setMarketStatus(market.status));
    dispatch(setStocks(stamped));
    dispatch(setOrders(Array.isArray(orders) ? orders : []));
    dispatch(setTrades(Array.isArray(trades) ? trades : []));
    // Re-fetch every book the user has already looked at.
    await Promise.all(Object.keys(getState().orderBook.books).map((symbol) => dispatch(fetchOrderBook(symbol))));
    dispatch(markSynced());
});
