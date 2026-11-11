/**
 * Instrument Details — deep dive into a single instrument.
 *
 * Quote, day statistics, depth and executions all come from the backend
 * (REST on load, WebSocket afterwards). The instrument is taken from the
 * route, so switching instruments is a navigation.
 */
import { useEffect } from 'react';
import { useParams, useNavigate } from 'react-router-dom';
import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { selectAllStocks, selectStockBySymbol, selectMarketLoaded } from '../markets/marketSlice';
import { fetchOrderBook, selectOrderBook, selectBestAsk, selectBestBid, selectSpread, selectMidPrice } from '../order-book/orderBookSlice';
import { selectTradesBySymbol } from '../trading/trading/tradesSlice';
import { PageHeader } from '../../components/ui/PageHeader';
import { Card } from '../../components/ui/Card';
import { Badge } from '../../components/ui/Badge';
import { Button } from '../../components/ui/Button';
import { EmptyState } from '../../components/ui/EmptyState';
import { LoadingSpinner } from '../../components/ui/LoadingSpinner';
import { PriceSeriesChart } from '../../components/ui/PriceSeriesChart';
import { OrderBookDepth } from '../../components/ui/OrderBookDepth';
import { Table } from '../../components/ui/table/Table.jsx';
import { TableHeader } from '../../components/ui/table/TableHeader.jsx';
import { TableBody } from '../../components/ui/table/TableBody.jsx';
import { TableRow } from '../../components/ui/table/TableRow.jsx';
import { TableHead } from '../../components/ui/table/TableHead.jsx';
import { TableCell } from '../../components/ui/table/TableCell.jsx';
import { formatCurrency } from '../../utils/format/formatCurrency';
import { formatCompact } from '../../utils/format/formatCompact';
import { formatPercent } from '../../utils/format/formatPercent';
import { formatTime } from '../../utils/format/formatTime';

export default function InstrumentDetails() {
    const { symbol } = useParams();
    const selectedSymbol = (symbol || 'AAPL').toUpperCase();
    const navigate = useNavigate();
    const dispatch = useAppDispatch();
    const marketLoaded = useAppSelector(selectMarketLoaded);
    const stocks = useAppSelector(selectAllStocks);
    const stock = useAppSelector(selectStockBySymbol(selectedSymbol));
    const { asks, bids } = useAppSelector(selectOrderBook(selectedSymbol));
    const bestAsk = useAppSelector(selectBestAsk(selectedSymbol));
    const bestBid = useAppSelector(selectBestBid(selectedSymbol));
    const spread = useAppSelector(selectSpread(selectedSymbol));
    const bookMid = useAppSelector(selectMidPrice(selectedSymbol));
    const recentTrades = useAppSelector(selectTradesBySymbol(selectedSymbol)).slice(0, 8);

    useEffect(() => {
        dispatch(fetchOrderBook(selectedSymbol));
    }, [dispatch, selectedSymbol]);

    if (!marketLoaded) {
        return (<div className="space-y-6"><PageHeader title={selectedSymbol} description="Detailed instrument view."/><div className="flex justify-center py-16"><LoadingSpinner /></div></div>);
    }
    if (!stock) {
        return (<div className="space-y-6"><PageHeader title={selectedSymbol} description="Detailed instrument view."/><Card><EmptyState title="Unknown instrument" description={`${selectedSymbol} is not in this simulator's instrument list.`} action={<Button onClick={() => navigate('/markets')}>Back to Markets</Button>}/></Card></div>);
    }
    const activeStock = stock;
    const mid = bookMid ?? activeStock.price;
    const hasQuote = activeStock.price !== null && activeStock.price !== undefined;
    const stats = [
        { label: 'Open', value: formatCurrency(activeStock.open) },
        { label: 'High', value: formatCurrency(activeStock.high) },
        { label: 'Low', value: formatCurrency(activeStock.low) },
        { label: 'Prev. close', value: formatCurrency(activeStock.previousClose) },
        { label: 'Spread', value: spread != null ? formatCurrency(spread) : '—' },
        { label: 'Mid Price', value: formatCurrency(mid) },
    ];
    return (<div className="space-y-6">
      <PageHeader title={`${activeStock.symbol} — ${activeStock.name}`} description="Detailed instrument view with chart, statistics and depth." action={<Button onClick={() => navigate(`/trading?symbol=${activeStock.symbol}`)}>
            Trade {activeStock.symbol}
          </Button>}/>

      <div className="flex max-w-full flex-wrap items-center gap-1 rounded-[10px] border border-[var(--line)] bg-[var(--card)] p-1 shadow-[var(--shadow)] w-fit">
        {stocks.map((s) => (<button key={s.symbol} onClick={() => navigate(`/instrument/${s.symbol}`)} className={`rounded-lg px-3 py-2 text-[13px] font-semibold transition-all duration-200 ${selectedSymbol === s.symbol
                ? 'bg-[var(--gold)] text-[#1a1405] shadow-sm'
                : 'text-[var(--mute)] hover:text-[var(--ink)] hover:bg-[var(--bg2)]'}`}>
            {s.symbol}
          </button>))}
      </div>

      <section className="rounded-2xl border border-[var(--line)] bg-[var(--card)] px-6 py-6 shadow-[var(--shadow)] sm:px-8 card-accent">
        <div className="flex flex-wrap items-start justify-between gap-4">
          <div>
            <div className="flex items-center gap-3">
              <h2 className="font-display text-[24px] font-bold tracking-tight text-[var(--ink)]">
                {formatCurrency(activeStock.price)}
              </h2>
              {hasQuote && (<Badge variant={(activeStock.change ?? 0) >= 0 ? 'positive' : 'negative'}>
                {formatPercent(activeStock.changePercent)}
              </Badge>)}
            </div>
            <p className="mt-1 text-[13px] text-[var(--mute)]">{activeStock.name}</p>
          </div>
          <div className="flex items-center gap-3 rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] px-4 py-2">
            <span className="text-[12.5px] font-semibold text-[var(--mute)]">
              {activeStock.source === 'historical' ? 'Historical' : 'No data'} · quote {formatTime(activeStock.quoteTime)}
            </span>
          </div>
        </div>

        <dl className="mt-6 grid grid-cols-2 gap-x-6 gap-y-4 border-t border-dashed border-[var(--line)] pt-6 sm:grid-cols-3 lg:grid-cols-6">
          {stats.map((s) => (<div key={s.label}>
              <dt className="text-[11px] font-semibold uppercase tracking-wider text-[var(--ink-faint)]">{s.label}</dt>
              <dd className="mt-0.5 font-mono text-[13px] font-semibold tabular-nums text-[var(--ink-soft)]">
                {s.value}
              </dd>
            </div>))}
        </dl>
      </section>

      <div className="grid gap-6 lg:grid-cols-12">
        <div className="space-y-6 lg:col-span-7">
          <Card title={`Price — ${activeStock.symbol}`} description="Recent quote history from the backend">
            <PriceSeriesChart symbol={activeStock.symbol} height={280}/>
          </Card>

          <Card title="Market depth" description="Click a level to pre-fill an order">
            {asks.length === 0 && bids.length === 0 ? (<p className="py-4 text-center text-[13px] text-[var(--mute)]">No resting orders for this instrument.</p>) : (<OrderBookDepth asks={asks.slice(0, 8)} bids={bids.slice(0, 8)} midPrice={mid} limit={8} onSelectPrice={(price, side) => navigate(`/trading?symbol=${activeStock.symbol}&price=${price}&side=${side}`)}/>)}
          </Card>
        </div>

        <div className="space-y-6 lg:col-span-5">
          <Card title="Key Statistics" description={`${activeStock.symbol} · ${activeStock.sector || 'n/a'}`}>
            <dl className="divide-y divide-[var(--line)]">
              <div className="flex items-center justify-between py-2.5 first:pt-0 last:pb-0">
                <dt className="text-[12.5px] text-[var(--mute)]">Day Range</dt>
                <dd className="font-mono text-[13px] font-semibold tabular-nums text-[var(--ink)]">
                  {formatCurrency(activeStock.low)} — {formatCurrency(activeStock.high)}
                </dd>
              </div>
              <div className="flex items-center justify-between py-2.5 first:pt-0 last:pb-0">
                <dt className="text-[12.5px] text-[var(--mute)]">Open</dt>
                <dd className="font-mono text-[13px] font-semibold tabular-nums text-[var(--ink)]">
                  {formatCurrency(activeStock.open)}
                </dd>
              </div>
              <div className="flex items-center justify-between py-2.5 first:pt-0 last:pb-0">
                <dt className="text-[12.5px] text-[var(--mute)]">Volume</dt>
                <dd className="font-mono text-[13px] font-semibold tabular-nums text-[var(--ink)]">
                  {formatCompact(activeStock.volume)} <span className="text-[11px] font-normal text-[var(--ink-faint)]">simulator, today</span>
                </dd>
              </div>
              <div className="flex items-center justify-between py-2.5 first:pt-0 last:pb-0">
                <dt className="text-[12.5px] text-[var(--mute)]">Best Bid</dt>
                <dd className="font-mono text-[13px] font-semibold tabular-nums text-[var(--ok)]">
                  {bestBid ? formatCurrency(bestBid.price) : '—'}
                </dd>
              </div>
              <div className="flex items-center justify-between py-2.5 first:pt-0 last:pb-0">
                <dt className="text-[12.5px] text-[var(--mute)]">Best Ask</dt>
                <dd className="font-mono text-[13px] font-semibold tabular-nums text-[var(--bad)]">
                  {bestAsk ? formatCurrency(bestAsk.price) : '—'}
                </dd>
              </div>
            </dl>
          </Card>

          <Card title="Recent Trades" description={`${activeStock.symbol} executions`}>
            {recentTrades.length === 0 ? (<p className="py-4 text-center text-[13px] text-[var(--mute)]">No recent trades for this instrument.</p>) : (<div className="-mx-5 -mb-5">
                <Table dense>
                  <TableHeader>
                    <TableRow>
                      <TableHead className="px-5">Side</TableHead>
                      <TableHead align="right" className="px-5">Price</TableHead>
                      <TableHead align="right" className="px-5">Qty</TableHead>
                      <TableHead align="right" className="px-5">Executed</TableHead>
                    </TableRow>
                  </TableHeader>
                  <TableBody>
                    {recentTrades.map((t) => (<TableRow key={t.id}>
                        <TableCell className="px-5">
                          <Badge variant={t.takerSide === 'buy' ? 'positive' : 'negative'}>
                            {(t.takerSide || '').toUpperCase()}
                          </Badge>
                        </TableCell>
                        <TableCell align="right" mono className="px-5">
                          {formatCurrency(t.price)}
                        </TableCell>
                        <TableCell align="right" mono className="px-5 text-[var(--mute)]">
                          {t.quantity.toLocaleString()}
                        </TableCell>
                        <TableCell align="right" mono className="px-5 text-[var(--ink-faint)]">
                          {formatTime(t.executedAt)}
                        </TableCell>
                      </TableRow>))}
                  </TableBody>
                </Table>
              </div>)}
          </Card>
        </div>
      </div>
    </div>);
}
