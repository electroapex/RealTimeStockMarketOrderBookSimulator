/**
 * Application shell — sets up client-side routing with the layout.
 *
 * Full application routing for all 14 pages.
 */
import { BrowserRouter, Routes, Route } from "react-router-dom";
import { Provider } from "react-redux";
import { store } from "./store/store";
import { AppLayout } from "../components/layout/AppLayout";
import { ThemeShell } from "../components/layout/ThemeShell";

import { WebSocketConnector } from "../components/layout/WebSocketConnector";
import { OfflineStatusBar } from "../components/layout/OfflineStatusBar";
import { ConnectivityMonitor } from "../components/layout/ConnectivityMonitor";
import Dashboard from "../pages/dashboard/Dashboard";
import Analytics from "../pages/analytics/Analytics";
import Markets from "../pages/markets/Markets";
import OrderBook from "../pages/order-book/OrderBook";
import Watchlist from "../pages/watchlist/Watchlist";
import Trading from "../pages/trading/trading/Trading";
import OpenOrders from "../pages/trading/open-orders/OpenOrders";
import TradeHistory from "../pages/trading/history/TradeHistory";
import Portfolio from "../pages/portfolio/Portfolio";
import Positions from "../pages/portfolio/Positions";
import Notifications from "../pages/notifications/Notifications";
import Settings from "../pages/settings/Settings";
import InstrumentDetails from "../pages/instrument-details/InstrumentDetails";
import MarketActivity from "../pages/market-activity/MarketActivity";
import PricesPortfolio from "../pages/prices-portfolio/PricesPortfolio";

export default function App() {
  return (
    <Provider store={store}>
      <ThemeShell>
      <BrowserRouter>
        <Routes>
          <Route element={<AppLayout />}>
            <Route index element={<Dashboard />} />
            <Route path="analytics" element={<Analytics />} />

            <Route path="markets" element={<Markets />} />
            <Route path="order-book" element={<OrderBook />} />
            <Route path="watchlist" element={<Watchlist />} />
            <Route path="instrument/:symbol" element={<InstrumentDetails />} />
            <Route path="activity" element={<MarketActivity />} />

            <Route path="trading" element={<Trading />} />
            <Route path="orders/open" element={<OpenOrders />} />
            <Route path="history/trades" element={<TradeHistory />} />

            <Route path="portfolio" element={<Portfolio />} />
            <Route path="portfolio/positions" element={<Positions />} />
            <Route path="notifications" element={<Notifications />} />
            <Route path="settings" element={<Settings />} />
            <Route path="prices-portfolio" element={<PricesPortfolio />} />

            <Route path="*" element={<Dashboard />} />
          </Route>
        </Routes>
      </BrowserRouter>
      <WebSocketConnector />
      <ConnectivityMonitor />
      <OfflineStatusBar />
      </ThemeShell>
    </Provider>
  );
}
