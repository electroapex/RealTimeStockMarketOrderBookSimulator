/**
 * Order Book — depth for a single instrument.
 *
 * Depth comes from GET /api/orderbook/:symbol and is replaced by
 * `orderbook.update` WebSocket events. The recent-executions panel lists
 * real trades from the database.
 */
import { useState, useEffect } from 'react';
import { useNavigate } from 'react-router-dom';
import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { fetchOrderBook, selectOrderBook, selectBestAsk, selectBestBid, selectSpread, selectMidPrice, selectTotalAskVolume, selectTotalBidVolume } from './orderBookSlice';
import { selectAllStocks, selectStockBySymbol } from '../markets/marketSlice';
import { selectTradesBySymbol } from '../trading/trading/tradesSlice';
import { PageHeader } from '../../components/ui/PageHeader';
import { Card } from '../../components/ui/Card';
import { Badge } from '../../components/ui/Badge';
import { EmptyState } from '../../components/ui/EmptyState';
import { DepthChart } from '../../components/ui/DepthChart';
import { OrderBookDepth } from '../../components/ui/OrderBookDepth';
import { formatCurrency } from '../../utils/format/formatCurrency';
import { formatTime } from '../../utils/format/formatTime';

export default function OrderBook() {
    const dispatch = useAppDispatch();
    const navigate = useNavigate();
    const [selectedSymbol, setSelectedSymbol] = useState('AAPL');
    const stocks = useAppSelector(selectAllStocks);
    const stock = useAppSelector(selectStockBySymbol(selectedSymbol));
    const { asks, bids, loaded } = useAppSelector(selectOrderBook(selectedSymbol));
    const bestAsk = useAppSelector(selectBestAsk(selectedSymbol));
    const bestBid = useAppSelector(selectBestBid(selectedSymbol));
    const spread = useAppSelector(selectSpread(selectedSymbol));
    const mid = useAppSelector(selectMidPrice(selectedSymbol));
    const totalAskQty = useAppSelector(selectTotalAskVolume(selectedSymbol));
    const totalBidQty = useAppSelector(selectTotalBidVolume(selectedSymbol));
    const trades = useAppSelector(selectTradesBySymbol(selectedSymbol));

    useEffect(() => {
        dispatch(fetchOrderBook(selectedSymbol));
    }, [dispatch, selectedSymbol]);

    const totalLiquidity = totalBidQty + totalAskQty;
    const bidRatio = totalLiquidity > 0 ? Math.round((totalBidQty / totalLiquidity) * 100) : null;
    const reference = mid ?? stock?.price ?? null;

    const summaryRows = [
        { label: 'Best bid', value: formatCurrency(bestBid?.price), emphasis: 'positive' },
        { label: 'Best ask', value: formatCurrency(bestAsk?.price), emphasis: 'negative' },
        { label: 'Spread', value: spread != null && reference > 0 ? `${formatCurrency(spread)} (${((spread / reference) * 100).toFixed(3)}%)` : '—' },
        { label: 'Mid price', value: formatCurrency(mid) },
        { label: 'Market quote', value: formatCurrency(stock?.price) },
        { label: 'Bid volume', value: `${totalBidQty.toLocaleString()} shares` },
        { label: 'Ask volume', value: `${totalAskQty.toLocaleString()} shares` },
        { label: 'Imbalance', value: bidRatio != null ? `${bidRatio}% bid / ${100 - bidRatio}% ask` : '—' },
    ];
    const isEmpty = loaded && asks.length === 0 && bids.length === 0;

    return (<div className="space-y-6">
      <PageHeader title="Order Book" description="Resting orders for the selected instrument, from the matching engine."/>

      <div className="flex flex-wrap items-center justify-between gap-4 rounded-2xl border border-[var(--line)] bg-[var(--card)] px-6 py-4 shadow-[var(--shadow)]">
        <div className="flex max-w-full items-center gap-1 overflow-x-auto rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] p-1">
          {stocks.map((s) => (<button key={s.symbol} onClick={() => setSelectedSymbol(s.symbol)} className={`rounded-lg px-4 py-2 text-[13px] font-semibold transition-all duration-200 ${selectedSymbol === s.symbol
                ? 'bg-[var(--gold)] text-[#1a1405] shadow-sm'
                : 'text-[var(--mute)] hover:text-[var(--ink)] hover:bg-[var(--card2)]'}`}>
              {s.symbol}
            </button>))}
        </div>
        <p className="text-[12.5px] font-semibold text-[var(--mute)]">Depth updates over WebSocket</p>
      </div>

      <div className="grid gap-6 lg:grid-cols-12">
        <div className="lg:col-span-7">
          {isEmpty ? (<Card><EmptyState title="Empty book" description={`No resting orders for ${selectedSymbol}. Place a limit order on the Trading page.`}/></Card>) : (<OrderBookDepth asks={asks} bids={bids} midPrice={reference} onSelectPrice={(price, s) => navigate(`/trading?symbol=${selectedSymbol}&price=${price}&side=${s}`)}/>)}
          {!isEmpty && (<div className="mt-6"><Card title="Cumulative depth" description="Quantity available at or better than each price"><DepthChart bids={bids} asks={asks}/></Card></div>)}
          <p className="mt-2 px-1 text-[11.5px] text-[var(--ink-faint)]">Click any level to start an order at that price.</p>
        </div>

        <div className="space-y-6 lg:col-span-5">
          <Card title="Book summary" description={`${selectedSymbol} depth snapshot`}>
            <dl className="divide-y divide-[var(--line)]">
              {summaryRows.map((row) => (<div key={row.label} className="flex items-center justify-between py-2.5 first:pt-0 last:pb-0">
                  <dt className="text-[12.5px] text-[var(--mute)]">{row.label}</dt>
                  <dd className={`font-mono text-[13px] font-semibold tabular-nums ${row.emphasis === 'positive' ? 'text-[var(--ok)]' : row.emphasis === 'negative' ? 'text-[var(--bad)]' : 'text-[var(--ink)]'}`}>
                    {row.value}
                  </dd>
                </div>))}
            </dl>
          </Card>

          <Card title="Order flow" description="Recent executions for this instrument">
            {trades.length === 0 ? (<p className="py-4 text-center text-[12.5px] text-[var(--mute)]">No trades yet for {selectedSymbol}.</p>) : (<div className="-mx-5 -mb-5 divide-y divide-[var(--line)]">
              {trades.slice(0, 6).map((t) => (<div key={t.id} className="flex items-center justify-between px-5 py-2.5">
                  <div className="flex items-center gap-2.5">
                    <Badge variant={t.takerSide === 'buy' ? 'positive' : 'negative'}>{(t.takerSide || '').toUpperCase()}</Badge>
                    <span className="text-[12px] text-[var(--mute)]">{formatTime(t.executedAt)}</span>
                  </div>
                  <div className="font-mono text-[12px] tabular-nums text-[var(--mute)]">
                    {formatCurrency(t.price)} <span className="text-[var(--ink-faint)]">{t.quantity.toLocaleString()}</span>
                  </div>
                </div>))}
            </div>)}
          </Card>
        </div>
      </div>
    </div>);
}
