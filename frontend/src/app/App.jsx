/**
 * Application shell — sets up client-side routing with the layout.
 *
 * Full application routing for all 14 pages.
 */
import { BrowserRouter, Routes, Route } from 'react-router-dom';
import { Provider } from 'react-redux';
import { store } from './store/store';
import { AppLayout } from '../components/layout/AppLayout';
import { Toast } from '../components/ui/Toast';
import { WebSocketConnector } from '../components/layout/WebSocketConnector';
import { OfflineStatusBar } from '../components/layout/OfflineStatusBar';
import { ConnectivityMonitor } from '../components/layout/ConnectivityMonitor';
import Dashboard from '../features/dashboard/Dashboard';
import Analytics from '../features/analytics/Analytics';
import Markets from '../features/markets/Markets';
import OrderBook from '../features/order-book/OrderBook';
import Watchlist from '../features/watchlist/Watchlist';
import Trading from '../features/trading/Trading';
import OpenOrders from '../features/trading/OpenOrders';
import TradeHistory from '../features/trading/TradeHistory';
import Portfolio from '../features/portfolio/Portfolio';
import Positions from '../features/portfolio/Positions';
import Notifications from '../features/notifications/Notifications';
import Settings from '../features/settings/Settings';
import InstrumentDetails from '../features/instrument-details/InstrumentDetails';
import Simulation from '../features/simulation/Simulation';
import MarketActivity from '../features/market-activity/MarketActivity';
import PricesPortfolio from '../features/prices-portfolio/PricesPortfolio';
export default function App() {
    return (<Provider store={store}>
      <BrowserRouter>
        <Routes>
          <Route element={<AppLayout />}>
            <Route index element={<Dashboard />}/>
            <Route path="analytics" element={<Analytics />}/>

            <Route path="markets" element={<Markets />}/>
            <Route path="order-book" element={<OrderBook />}/>
            <Route path="watchlist" element={<Watchlist />}/>
            <Route path="instrument/:symbol" element={<InstrumentDetails />}/>
            <Route path="simulation" element={<Simulation />}/>
            <Route path="activity" element={<MarketActivity />}/>

            <Route path="trading" element={<Trading />}/>
            <Route path="orders/open" element={<OpenOrders />}/>
            <Route path="history/trades" element={<TradeHistory />}/>

            <Route path="portfolio" element={<Portfolio />}/>
            <Route path="portfolio/positions" element={<Positions />}/>
            <Route path="notifications" element={<Notifications />}/>
            <Route path="settings" element={<Settings />}/>
            <Route path="prices-portfolio" element={<PricesPortfolio />}/>

            <Route path="*" element={<Dashboard />}/>
          </Route>
        </Routes>
      </BrowserRouter>
      <Toast />
      <WebSocketConnector />
      <ConnectivityMonitor />
      <OfflineStatusBar />
    </Provider>);
}
