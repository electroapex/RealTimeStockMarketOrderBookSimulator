/**
 * Trading Feature — order placement against the real matching engine.
 *
 * Instrument, buy/sell, order type, price, quantity and submit. The chart,
 * depth and open-orders list all read the Redux state that the backend
 * fills over REST and keeps current over WebSocket; nothing here is mocked.
 */
import { useEffect, useState } from 'react';
import { useSearchParams } from 'react-router-dom';
import { useAppDispatch, useAppSelector } from '../../../app/store/hooks';
import { submitOrder, cancelOrderThunk, selectOpenOrders } from './tradingSlice';
import { selectAllStocks, selectStockBySymbol, selectMarketLoaded } from '../../markets/marketSlice';
import { fetchOrderBook, selectOrderBook } from '../../order-book/orderBookSlice';
import { addNotification } from '../../notifications/notificationsSlice';
import { selectPortfolioAccount, setPortfolioAccount } from '../../portfolio/portfolioAccountSlice';
import { getPortfolioAccount } from '../../../api/portfolio/portfolio.api';
import { PageHeader } from '../../../components/ui/PageHeader';
import { Card } from '../../../components/ui/Card';
import { Badge } from '../../../components/ui/Badge';
import { LoadingSpinner } from '../../../components/ui/LoadingSpinner';
import { BalanceReconciliation } from '../../../components/portfolio/BalanceReconciliation';
import { PriceSeriesChart } from '../../../components/ui/PriceSeriesChart';
import { CandlestickChart } from '../../../components/ui/CandlestickChart';
import { OrderBookDepth } from '../../../components/ui/OrderBookDepth';
import { OrderEntryForm } from '../components/OrderEntryForm';
import { OpenOrdersTable } from '../components/OpenOrdersTable';
import { formatCurrency } from '../../../utils/format/formatCurrency';
import { formatPercent } from '../../../utils/format/formatPercent';

export default function Trading() {
    const dispatch = useAppDispatch();
    const [searchParams] = useSearchParams();
    const stocks = useAppSelector(selectAllStocks);
    const marketLoaded = useAppSelector(selectMarketLoaded);
    const openOrders = useAppSelector(selectOpenOrders);
    const isSubmitting = useAppSelector((s) => s.trading.isSubmitting);

    const [selectedSymbol, setSelectedSymbol] = useState((searchParams.get('symbol') || 'AAPL').toUpperCase());
    const [prefillPrice, setPrefillPrice] = useState(searchParams.get('price') ?? undefined);
    const [prefillSide, setPrefillSide] = useState(searchParams.get('side') === 'sell' ? 'sell' : 'buy');
    // Changing the key remounts the form, which is how a depth-level click
    // or a symbol change pre-fills price and side.
    const [formKey, setFormKey] = useState(0);

    const activeStock = useAppSelector(selectStockBySymbol(selectedSymbol));
    const { asks, bids } = useAppSelector(selectOrderBook(selectedSymbol));
    const account = useAppSelector(selectPortfolioAccount);

    // Recompute P&L from the live quote store so it keeps moving between the
    // backend's portfolio.update events. The backend value is the baseline
    // (it already accounts for FX); the ratio scales it by the price move.
    const liveHoldings = (account?.holdings || []).map((h) => {
        const live = stocks.find((s) => s.symbol === h.symbol);
        const livePrice = live?.price ?? h.marketPrice;
        const ratio = h.marketPrice ? livePrice / h.marketPrice : 1;
        const livePnl = Number(h.unrealizedPnl || 0) + (Number(h.marketValue || 0) * ratio - Number(h.marketValue || 0));
        return { ...h, livePrice, livePnl };
    });
    const totalUnrealizedPnl = liveHoldings.reduce((sum, h) => sum + h.livePnl, 0);
    const holdingsValue = liveHoldings.reduce((sum, h) => {
        const ratio = h.marketPrice ? h.livePrice / h.marketPrice : 1;
        return sum + Number(h.marketValue || 0) * ratio;
    }, 0);

    useEffect(() => {
        dispatch(fetchOrderBook(selectedSymbol));
    }, [dispatch, selectedSymbol]);

    useEffect(() => {
        getPortfolioAccount('USD').then((d) => dispatch(setPortfolioAccount(d?.data ?? d))).catch(() => {});
    }, [dispatch, selectedSymbol]);

    function selectSymbol(symbol) {
        setSelectedSymbol(symbol);
        setPrefillPrice(undefined);
        setFormKey((k) => k + 1);
    }

    function notify(type, title, message) {
        // oxlint-disable-next-line react/purity
        const now = Date.now();
        dispatch(addNotification({ id: `notif_${now}_${Math.random().toString(36).slice(2, 6)}`, type, title, message, timestamp: now, read: false }));
    }

    const handleOrderSubmit = async (order) => {
        const result = await dispatch(submitOrder(order));
        if (!submitOrder.fulfilled.match(result)) {
            notify('error', 'Order not placed', result.error?.message || 'The backend rejected the order.');
            return;
        }
        const placed = result.payload;
        getPortfolioAccount('USD').then((d) => dispatch(setPortfolioAccount(d?.data ?? d))).catch(() => {});
        const summary = `${order.side === 'buy' ? 'Buy' : 'Sell'} ${order.quantity} ${order.symbol}`;
        if (placed.status === 'filled') notify('success', 'Order filled', `${summary} @ avg ${formatCurrency(placed.avgPrice)}`);
        else if (placed.filled > 0) notify('info', placed.status === 'cancelled' ? 'Partially filled, remainder cancelled' : 'Partially filled', `${summary}: ${placed.filled} of ${placed.quantity} executed`);
        else if (placed.status === 'cancelled') notify('warning', 'Order cancelled', `${summary}: nothing could be executed (${placed.timeInForce === 'GTC' ? 'no liquidity for a market order' : `${placed.timeInForce} condition not met`})`);
        else if (placed.triggerPrice && !placed.triggered) notify('success', 'Stop order armed', `${summary}: waiting for trigger ${formatCurrency(placed.triggerPrice)}`);
        else notify('success', 'Order placed', `${summary} resting in the book`);
    };

    const handleCancelOrder = async (id) => {
        const result = await dispatch(cancelOrderThunk(id));
        if (!cancelOrderThunk.fulfilled.match(result)) {
            notify('error', 'Cancel failed', result.error?.message || 'The order could not be cancelled.');
            return;
        }
        getPortfolioAccount('USD').then((d) => dispatch(setPortfolioAccount(d?.data ?? d))).catch(() => {});
    };

    if (!marketLoaded) {
        return (<div className="space-y-6">
          <PageHeader title="Trading" description="Place an order against the historical market."/>
          <div className="flex justify-center py-16"><LoadingSpinner /></div>
        </div>);
    }

    return (<div className="space-y-6">
      <PageHeader title="Trading" description="Place an order against the historical market."/>

      <div className="flex flex-wrap items-center justify-between gap-4 rounded-2xl border border-[var(--line)] bg-[var(--card)] px-6 py-4 shadow-[var(--shadow)]">
        <div className="flex min-w-0 items-center gap-4">
          <div className="flex max-w-full items-center gap-1 overflow-x-auto rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] p-1 scrollbar-none">
            {stocks.map((s) => (<button key={s.symbol} onClick={() => selectSymbol(s.symbol)} className={`rounded-lg px-3 py-2 text-[13px] font-semibold transition-all duration-200 ${selectedSymbol === s.symbol
                ? 'bg-[var(--gold)] text-[#1a1405] shadow-sm'
                : 'text-[var(--mute)] hover:text-[var(--ink)] hover:bg-[var(--card2)]'}`}>
                {s.symbol}
              </button>))}
          </div>
          <p className="hidden text-[14px] font-semibold text-[var(--ink)] sm:block">{activeStock?.name ?? 'Unknown instrument'}</p>
        </div>

        <div className="flex items-center gap-6">
          <div className="text-right">
            <p className="text-[11px] font-bold uppercase tracking-wider text-[var(--ink-faint)]">Market price</p>
            <p className="font-mono text-[18px] font-bold tabular-nums text-[var(--ink)] tracking-tight">
              {formatCurrency(activeStock?.price)}
            </p>
          </div>
          <div className="text-right">
            <p className="text-[11px] font-bold uppercase tracking-wider text-[var(--ink-faint)]">Change</p>
            <p className={`font-mono text-[14px] font-bold tabular-nums tracking-tight ${(activeStock?.change ?? 0) >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>
              {formatPercent(activeStock?.changePercent)}
            </p>
          </div>
          <div className="text-right">
            <p className="text-[11px] font-bold uppercase tracking-wider text-[var(--ink-faint)]">Last trade</p>
            <p className="font-mono text-[14px] font-bold tabular-nums tracking-tight text-[var(--ink)]">
              {activeStock?.lastTradePrice != null ? formatCurrency(activeStock.lastTradePrice) : '—'}
            </p>
          </div>
        </div>
      </div>

      <div className="grid gap-6 lg:grid-cols-12">
        <div className="space-y-6 lg:col-span-8">
          <Card title={`Price — ${selectedSymbol}`} description="Recent quote history from the backend">
            <PriceSeriesChart symbol={selectedSymbol} height={300}/>
          </Card>

          <Card title={`Candles — ${selectedSymbol}`} description="OHLCV candles from the backend (historical aggregation or executed trades)">
            <CandlestickChart symbol={selectedSymbol} height={300}/>
          </Card>

          <Card title="Market depth" description="Resting orders in this simulator. Click a level to pre-fill the order">
            <OrderBookDepth asks={asks.slice(0, 6)} bids={bids.slice(0, 6)} midPrice={activeStock?.price} limit={6} onSelectPrice={(price, side) => {
            setPrefillPrice(price.toFixed(2));
            setPrefillSide(side);
            setFormKey((k) => k + 1);
        }}/>
          </Card>
        </div>

        <div className="lg:col-span-4 space-y-6">
          <OrderEntryForm key={formKey} symbol={selectedSymbol} currentPrice={activeStock?.price} orderBook={{ asks, bids }} initialSide={prefillSide} initialPrice={prefillPrice} isSubmitting={isSubmitting} onSubmit={handleOrderSubmit}/>

          <Card title="Balance & P&L" description="Cash is separate — P&L is not deducted from the balance">
            <div className="space-y-3">
              <div className="flex items-center justify-between">
                <span className="text-[12px] font-semibold text-[var(--mute)]">Cash balance</span>
                <span className="font-mono text-[15px] font-bold tabular-nums text-[var(--ink)]">{formatCurrency(account?.cashBalance ?? 0)}</span>
              </div>
              <div className="flex items-center justify-between">
                <span className="text-[12px] font-semibold text-[var(--mute)]">Holdings value</span>
                <span className="font-mono text-[15px] font-bold tabular-nums text-[var(--ink)]">{formatCurrency(holdingsValue)}</span>
              </div>
              <div className="flex items-center justify-between">
                <span className="text-[12px] font-semibold text-[var(--mute)]">Total value</span>
                <span className="font-mono text-[15px] font-bold tabular-nums text-[var(--ink)]">{formatCurrency(account?.totalValue ?? 0)}</span>
              </div>
              <div className="flex items-center justify-between">
                <span className="text-[12px] font-semibold text-[var(--mute)]">Unrealized P&L</span>
                <span className={`font-mono text-[15px] font-bold tabular-nums ${totalUnrealizedPnl >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(totalUnrealizedPnl)}</span>
              </div>
              <div className="flex items-center justify-between">
                <span className="text-[12px] font-semibold text-[var(--mute)]">Realized P&L</span>
                <span className={`font-mono text-[15px] font-bold tabular-nums ${(account?.realizedPnl ?? 0) >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(account?.realizedPnl ?? 0)}</span>
              </div>
              {liveHoldings.length > 0 && (
                <div className="space-y-1.5 rounded-xl border border-[var(--line)] bg-[var(--bg2)] p-3">
                  <p className="text-[12px] font-semibold text-[var(--ink)]">Open positions</p>
                  {liveHoldings.map((h) => (
                    <div key={h.symbol} className="flex items-center justify-between gap-2 text-[12px]">
                      <span className="min-w-0 truncate text-[var(--mute)]">
                        <span className="font-semibold text-[var(--ink)]">{h.symbol}</span>
                        {' · '}{Number(h.quantity).toLocaleString()} @ {formatCurrency(h.avgPrice)}
                      </span>
                      <span className={`shrink-0 font-mono tabular-nums ${h.livePnl >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(h.livePnl)}</span>
                    </div>
                  ))}
                </div>
              )}
              {(() => {
                const h = liveHoldings.find((x) => x.symbol === selectedSymbol);
                if (!h) {
                  return <p className="text-[12px] text-[var(--mute)]">No {selectedSymbol} position{liveHoldings.length > 0 ? ` (open: ${liveHoldings.map((x) => x.symbol).join(', ')})` : ''}.</p>;
                }
                const tp = Number(h.takeProfit || 0);
                const sl = Number(h.stopLoss || 0);
                return (
                    <div className="space-y-2 rounded-xl border border-[var(--line)] bg-[var(--bg2)] p-3">
                        <p className="text-[12px] font-semibold text-[var(--ink)]">{selectedSymbol} position</p>
                        <div className="flex items-center justify-between text-[12px]">
                            <span className="text-[var(--mute)]">Qty</span>
                            <span className="font-mono tabular-nums text-[var(--ink)]">{Number(h.quantity).toLocaleString()}</span>
                        </div>
                        <div className="flex items-center justify-between text-[12px]">
                            <span className="text-[var(--mute)]">Avg price</span>
                            <span className="font-mono tabular-nums text-[var(--ink)]">{formatCurrency(h.avgPrice)}</span>
                        </div>
                        <div className="flex items-center justify-between text-[12px]">
                            <span className="text-[var(--mute)]">Market price</span>
                            <span className="font-mono tabular-nums text-[var(--ink)]">{formatCurrency(h.livePrice)}</span>
                        </div>
                        <div className="flex items-center justify-between text-[12px]">
                            <span className="text-[var(--mute)]">Unrealized P&L</span>
                            <span className={`font-mono tabular-nums ${h.livePnl >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(h.livePnl)}</span>
                        </div>
                        <div className="flex items-center justify-between text-[12px]">
                            <span className="text-[var(--mute)]">Take profit</span>
                            <span className="font-mono tabular-nums text-[var(--ink)]">{tp > 0 ? formatCurrency(tp) : 'not set'}</span>
                        </div>
                        <div className="flex items-center justify-between text-[12px]">
                            <span className="text-[var(--mute)]">Stop loss</span>
                            <span className="font-mono tabular-nums text-[var(--ink)]">{sl > 0 ? formatCurrency(sl) : 'not set'}</span>
                        </div>
                        {tp <= 0 && sl <= 0 && (
                            <p className="mt-1 text-[11px] font-semibold text-[var(--bad)]">⚠ No TP/SL set — your account can be whitewashed.</p>
                        )}
                    </div>
                );
              })()}
            </div>
          </Card>

          <Card title="Equity reconciliation" description="Live bridge: deposits → cash + holdings → P&L">
            <BalanceReconciliation
              account={account}
              cashBalance={account?.cashBalance ?? 0}
              holdingsValue={holdingsValue}
              unrealizedPnl={totalUnrealizedPnl}
              compact
            />
          </Card>
        </div>
      </div>

      <Card title="Open orders" description={`${openOrders.length} working order${openOrders.length === 1 ? '' : 's'} in the simulator`} action={openOrders.length > 0 ? (<Badge variant="neutral">{openOrders.length} active</Badge>) : undefined}>
        <OpenOrdersTable orders={openOrders} onCancelOrder={handleCancelOrder}/>
      </Card>
    </div>);
}
