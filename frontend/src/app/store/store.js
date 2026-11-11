/**
 * Redux store configuration.
 *
 * Combines all feature slices into a single store. The store is
 * designed so each feature owns its domain state and selectors
 * can derive shared values without duplication.
 */
import { configureStore } from "@reduxjs/toolkit";
import { marketReducer } from "../../pages/markets/marketSlice";
import { orderBookReducer } from "../../pages/order-book/orderBookSlice";
import { tradingReducer } from "../../pages/trading/trading/tradingSlice";
import { tradesReducer } from "../../pages/trading/trading/tradesSlice";
import { portfolioReducer } from "../../pages/portfolio/portfolioSlice";
import { portfolioAccountReducer } from "../../pages/portfolio/portfolioAccountSlice";
import { watchlistReducer } from "../../pages/watchlist/watchlistSlice";
import { notificationsReducer } from "../../pages/notifications/notificationsSlice";
import { preferencesReducer } from "../../pages/settings/preferencesSlice";
import { realtimeReducer } from "../../pages/realtime/realtimeSlice";
import { marketDataModeReducer } from "../../pages/market-data/marketDataModeSlice";
import { alertsReducer } from "../../pages/alerts/alertsSlice";
import { persistAlerts } from "../../pages/alerts/utils/alertsStorage.js";
import { replayReducer } from "../../pages/replay/replaySlice";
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
  if (current !== lastAlerts) {
    lastAlerts = current;
    persistAlerts(current);
  }
});
