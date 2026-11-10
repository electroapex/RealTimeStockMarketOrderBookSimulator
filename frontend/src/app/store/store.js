/**
 * Redux store configuration.
 *
 * Combines all feature slices into a single store. The store is
 * designed so each feature owns its domain state and selectors
 * can derive shared values without duplication.
 */
import { configureStore } from '@reduxjs/toolkit';
import { marketReducer } from '../../features/markets/marketSlice';
import { orderBookReducer } from '../../features/order-book/orderBookSlice';
import { tradingReducer } from '../../features/trading/tradingSlice';
import { tradesReducer } from '../../features/trading/tradesSlice';
import { portfolioReducer } from '../../features/portfolio/portfolioSlice';
import { portfolioAccountReducer } from '../../features/portfolio/portfolioAccountSlice';
import { watchlistReducer } from '../../features/watchlist/watchlistSlice';
import { notificationsReducer } from '../../features/notifications/notificationsSlice';
import { preferencesReducer } from '../../features/settings/preferencesSlice';
import { realtimeReducer } from '../../features/realtime/realtimeSlice';
import { marketDataModeReducer } from '../../features/market-data/marketDataModeSlice';
import { alertsReducer, persistAlerts } from '../../features/alerts/alertsSlice';
import { replayReducer } from '../../features/replay/replaySlice';
export const store = configureStore({
    reducer: {
        market: marketReducer,
        orderBook: orderBookReducer,
        trading: tradingReducer,
        trades: tradesReducer,
        portfolio: portfolioReducer,
        portfolioAccount: portfolioAccountReducer,
        watchlist: watchlistReducer,
        notifications: notificationsReducer,
        preferences: preferencesReducer,
        realtime: realtimeReducer,
        marketDataMode: marketDataModeReducer,
        alerts: alertsReducer,
        replay: replayReducer,
    },
});
// Keep price alerts across reloads (browser-local; there are no accounts).
let lastAlerts = store.getState().alerts.items;
store.subscribe(() => {
    const current = store.getState().alerts.items;
    if (current !== lastAlerts) { lastAlerts = current; persistAlerts(current); }
});
