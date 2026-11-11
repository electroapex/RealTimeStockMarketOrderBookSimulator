/**
 * Dashboard — concise market overview.
 *
 * A calm, intentional page: market status, the selected instrument,
 * a watchlist snapshot, recent market movement and recent activity.
 */
import { useState } from 'react';
import { useNavigate } from 'react-router-dom';
import { useAppSelector } from '../../app/store/hooks';
import { selectAllStocks, selectStockBySymbol, selectMarketLoaded, selectTopGainers, selectTopLosers } from '../markets/marketSlice';
import { selectRecentTrades, selectTradesLoaded } from '../trading/trading/tradesSlice';
import { selectWatchlistSymbols } from '../watchlist/watchlistSlice';
import { PageHeader } from '../../components/ui/PageHeader';
import { Card } from '../../components/ui/Card';
import { Badge } from '../../components/ui/Badge';
import { Button } from '../../components/ui/Button';
import { LoadingSpinner } from '../../components/ui/LoadingSpinner';
import { Tabs } from '../../components/ui/Tabs';
import { PriceSeriesChart } from '../../components/ui/PriceSeriesChart';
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

export default function Dashboard() {
    const navigate = useNavigate();
    const [moverTab, setMoverTab] = useState('gainers');
    const marketLoaded = useAppSelector(selectMarketLoaded);
    const allStocks = useAppSelector(selectAllStocks);
    const activeSymbol = useAppSelector((s) => s.market.selectedSymbol);
    const activeStock = useAppSelector(selectStockBySymbol(activeSymbol)) ?? allStocks[0];
    const topGainers = useAppSelector(selectTopGainers);
    const topLosers = useAppSelector(selectTopLosers);
    const watchlistSymbols = useAppSelector(selectWatchlistSymbols);
    const recentTrades = useAppSelector(selectRecentTrades(5));
    const tradesLoaded = useAppSelector(selectTradesLoaded);

    const watchlistStocks = watchlistSymbols
        .slice(0, 6)
        .map((sym) => allStocks.find((s) => s.symbol === sym))
        .filter((s) => Boolean(s));
    const movers = moverTab === 'gainers' ? topGainers : topLosers;
    const sourceLabel = activeStock?.source === 'historical' ? 'Historical data' : 'No market data';

    if (!marketLoaded || !activeStock) {
        return (<div className="space-y-6">
          <PageHeader title="Dashboard" description="A concise view of the market and your selected instrument."/>
          <div className="flex justify-center py-16"><LoadingSpinner /></div>
        </div>);
    }
    return (<div className="space-y-6">
      <PageHeader title="Dashboard" description="A concise view of the market and your selected instrument."/>

      <section className="rounded-2xl border border-[var(--line)] bg-gradient-to-br from-[var(--card)] via-[var(--card2)] to-[var(--bg2)] px-6 py-6 shadow-[var(--shadow)] sm:px-8 sm:py-8 card-accent">
        <div className="flex flex-wrap items-start justify-between gap-6">
          <div className="min-w-0">
            <div className="flex items-center gap-2.5">
              <h2 className="font-display text-[22px] font-bold tracking-tight text-[var(--ink)]">
                {activeStock.symbol}
              </h2>
              <span className="text-[13px] text-[var(--mute)]">{activeStock.name}</span>
            </div>
            <div className="mt-3 flex items-baseline gap-3">
              <span className="font-mono text-[34px] font-bold tabular-nums tracking-tight text-[var(--ink)]">
                {formatCurrency(activeStock.price)}
              </span>
              <span className={`inline-flex items-center gap-1 rounded-lg px-2 py-1 font-mono text-[13px] font-semibold tabular-nums ${(activeStock.change ?? 0) >= 0 ? 'bg-[color-mix(in_srgb,var(--ok)_12%,transparent)] text-[var(--ok)]' : 'bg-[color-mix(in_srgb,var(--bad)_12%,transparent)] text-[var(--bad)]'}`}>
                {activeStock.change == null ? '—' : `${activeStock.change >= 0 ? '+' : ''}${formatCurrency(activeStock.change)}`}
                <span className="text-[11px]">({formatPercent(activeStock.changePercent)})</span>
              </span>
            </div>
          </div>

          <div className="flex items-center gap-3 rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] px-4 py-2">
            <span className="text-[12px] font-semibold tracking-tight text-[var(--ink)]">{sourceLabel}</span>
          </div>
        </div>

        <dl className="mt-6 grid grid-cols-2 gap-4 border-t border-dashed border-[var(--line)] pt-6 sm:grid-cols-4">
          {[
            ['Day open', formatCurrency(activeStock.open)],
            ['Day high', formatCurrency(activeStock.high)],
            ['Day low', formatCurrency(activeStock.low)],
            ['Simulator volume', formatCompact(activeStock.volume)],
          ].map(([label, value]) => (
            <div key={label} className="rounded-xl border border-[var(--line)] bg-[var(--bg2)] px-4 py-3">
              <dt className="text-[10.5px] font-semibold uppercase tracking-wider text-[var(--ink-faint)]">{label}</dt>
              <dd className="mt-1 font-mono text-[15px] font-bold tabular-nums text-[var(--ink)]">{value}</dd>
            </div>
          ))}
        </dl>
      </section>

      <div className="grid gap-6 lg:grid-cols-3">
        <div className="lg:col-span-2">
          <Card title={`Price — ${activeStock.symbol}`} description="Recent quote history from the backend" action={<Button variant="secondary" size="sm" onClick={() => navigate(`/trading?symbol=${activeStock.symbol}`)}>
                Trade
              </Button>}>
            <PriceSeriesChart symbol={activeStock.symbol} height={280}/>
          </Card>
        </div>

        <Card title="Market movement" description="Largest moves this session">
          <div className="mb-3">
            <Tabs value={moverTab} onChange={setMoverTab} tabs={[
            { value: 'gainers', label: 'Gainers' },
            { value: 'losers', label: 'Losers' },
        ]} className="w-full"/>
          </div>
          <div className="-mx-5 -mb-5">
            <Table dense>
              <TableHeader>
                <TableRow>
                  <TableHead className="px-5">Symbol</TableHead>
                  <TableHead align="right" className="px-5">
                    Price
                  </TableHead>
                  <TableHead align="right" className="px-5">
                    % Change
                  </TableHead>
                </TableRow>
              </TableHeader>
              <TableBody>
                {movers.map((stock) => (<TableRow key={stock.symbol} className="cursor-pointer" onClick={() => navigate(`/trading?symbol=${stock.symbol}`)}>
                    <TableCell className="px-5">
                      <span className="font-semibold text-[var(--ink)]">{stock.symbol}</span>
                    </TableCell>
                    <TableCell align="right" mono className="px-5">
                      {formatCurrency(stock.price)}
                    </TableCell>
                    <TableCell align="right" className="px-5">
                      <Badge variant={(stock.changePercent ?? 0) >= 0 ? 'positive' : 'negative'}>
                        {formatPercent(stock.changePercent)}
                      </Badge>
                    </TableCell>
                  </TableRow>))}
              </TableBody>
            </Table>
          </div>
        </Card>
      </div>

      <div className="grid gap-6 lg:grid-cols-2">
        <Card title="Watchlist" description="Instruments you are following" action={<Button variant="ghost" size="sm" onClick={() => navigate('/markets')}>
              View markets
            </Button>}>
          <div className="-mx-5 -mb-5">
            <Table dense>
              <TableHeader>
                <TableRow>
                  <TableHead className="px-5">Symbol</TableHead>
                  <TableHead align="right" className="px-5">
                    Price
                  </TableHead>
                  <TableHead align="right" className="px-5">
                    % Change
                  </TableHead>
                  <TableHead align="right" className="px-5">
                    Action
                  </TableHead>
                </TableRow>
              </TableHeader>
              <TableBody>
                {watchlistStocks.map((stock) => (<TableRow key={stock.symbol}>
                    <TableCell className="px-5">
                      <span className="font-semibold text-[var(--ink)]">{stock.symbol}</span>
                      <span className="ml-2 hidden text-[11.5px] text-[var(--ink-faint)] sm:inline">
                        {stock.name}
                      </span>
                    </TableCell>
                    <TableCell align="right" mono className="px-5">
                      {formatCurrency(stock.price)}
                    </TableCell>
                    <TableCell align="right" className="px-5">
                      <span className={`font-mono text-[12.5px] font-semibold tabular-nums ${(stock.changePercent ?? 0) >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>
                        {formatPercent(stock.changePercent)}
                      </span>
                    </TableCell>
                    <TableCell align="right" className="px-5">
                      <Button variant="ghost" size="sm" onClick={() => navigate(`/trading?symbol=${stock.symbol}`)}>
                        Trade
                      </Button>
                    </TableCell>
                  </TableRow>))}
              </TableBody>
            </Table>
          </div>
        </Card>

        <Card title="Recent activity" description="Latest executions in the simulator">
          {!tradesLoaded ? (<div className="flex justify-center py-8"><LoadingSpinner /></div>) : recentTrades.length === 0 ? (<p className="py-6 text-center text-[13px] text-[var(--mute)]">No trades executed yet.</p>) : (<div className="-mx-5 -mb-5">
            <Table dense>
              <TableHeader>
                <TableRow>
                  <TableHead className="px-5">Taker</TableHead>
                  <TableHead className="px-5">Symbol</TableHead>
                  <TableHead align="right" className="px-5">
                    Price
                  </TableHead>
                  <TableHead align="right" className="px-5">
                    Qty
                  </TableHead>
                  <TableHead align="right" className="px-5">
                    Time
                  </TableHead>
                </TableRow>
              </TableHeader>
              <TableBody>
                {recentTrades.map((trade) => (<TableRow key={trade.id}>
                    <TableCell className="px-5">
                      <Badge variant={trade.takerSide === 'buy' ? 'positive' : 'negative'}>
                        {(trade.takerSide || '').toUpperCase()}
                      </Badge>
                    </TableCell>
                    <TableCell className="px-5 font-semibold text-[var(--ink)]">{trade.symbol}</TableCell>
                    <TableCell align="right" mono className="px-5">
                      {formatCurrency(trade.price)}
                    </TableCell>
                    <TableCell align="right" mono className="px-5">
                      {trade.quantity.toLocaleString()}
                    </TableCell>
                    <TableCell align="right" mono className="px-5 text-[var(--mute)]">
                      {formatTime(trade.executedAt)}
                    </TableCell>
                  </TableRow>))}
              </TableBody>
            </Table>
          </div>)}
        </Card>
      </div>
    </div>);
}
