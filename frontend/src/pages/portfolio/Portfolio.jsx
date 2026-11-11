/**
 * Portfolio Feature — executed-activity overview.
 *
 * The simulator has no user accounts, cash balances or holdings, so this
 * page reports what is actually stored: totals, activity per instrument and
 * the latest executions. The backend's explanatory note is shown as-is.
 */
import { useEffect } from 'react';
import { useNavigate } from 'react-router-dom';
import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { fetchPortfolio, selectPortfolioSummary, selectPortfolioInstruments } from './portfolioSlice';
import { selectRecentTrades, selectTradesLoaded } from '../trading/trading/tradesSlice';
import { PageHeader } from '../../components/ui/PageHeader';
import { Card } from '../../components/ui/Card';
import { Button } from '../../components/ui/Button';
import { Badge } from '../../components/ui/Badge';
import { LoadingSpinner } from '../../components/ui/LoadingSpinner';
import { PositionsTable } from './components/PositionsTable';
import { Table } from '../../components/ui/table/Table.jsx';
import { TableHeader } from '../../components/ui/table/TableHeader.jsx';
import { TableBody } from '../../components/ui/table/TableBody.jsx';
import { TableRow } from '../../components/ui/table/TableRow.jsx';
import { TableHead } from '../../components/ui/table/TableHead.jsx';
import { TableCell } from '../../components/ui/table/TableCell.jsx';
import { formatCurrency } from '../../utils/format/formatCurrency';
import { formatTime } from '../../utils/format/formatTime';

export default function Portfolio() {
    const dispatch = useAppDispatch();
    const navigate = useNavigate();
    const summary = useAppSelector(selectPortfolioSummary);
    const instruments = useAppSelector(selectPortfolioInstruments);
    const { isLoading, error, note } = useAppSelector((s) => s.portfolio);
    const recentTrades = useAppSelector(selectRecentTrades(5));
    const tradesLoaded = useAppSelector(selectTradesLoaded);
    const tradeCount = useAppSelector((s) => s.trades.ids.length);

    useEffect(() => {
        dispatch(fetchPortfolio());
    }, [dispatch, tradeCount]);

    const totalVolume = instruments.reduce((sum, i) => sum + i.volume, 0);
    const stat = (value) => (isLoading && !summary ? '...' : value);

    return (<div className="space-y-6">
      <PageHeader title="Portfolio" description="Executed activity stored in the simulator."/>
      {error && <p role="alert" className="text-[13px] text-[var(--bad)]">Could not load activity: {error}</p>}

      <section className="rounded-2xl border border-[var(--line)] bg-[var(--card)] px-6 py-6 shadow-[var(--shadow)] sm:px-8 sm:py-8 card-accent">
        <div className="grid gap-6 sm:grid-cols-2 lg:grid-cols-4">
          <div>
            <p className="text-[11px] font-bold tracking-widest uppercase text-[var(--ink-faint)]">Notional traded</p>
            <p className="mt-1 font-mono text-[28px] font-bold tabular-nums text-[var(--ink)] tracking-tight">
              {stat(summary ? formatCurrency(summary.notional) : '—')}
            </p>
          </div>
          <div>
            <p className="text-[11px] font-bold tracking-widest uppercase text-[var(--ink-faint)]">Trades executed</p>
            <p className="mt-1 font-mono text-[20px] font-bold tabular-nums text-[var(--ink)] tracking-tight">
              {stat(summary ? summary.tradeCount.toLocaleString() : '—')}
            </p>
          </div>
          <div>
            <p className="text-[11px] font-bold tracking-widest uppercase text-[var(--ink-faint)]">Shares traded</p>
            <p className="mt-1 font-mono text-[20px] font-bold tabular-nums text-[var(--ink)] tracking-tight">
              {stat(summary ? summary.volume.toLocaleString() : '—')}
            </p>
          </div>
          <div>
            <p className="text-[11px] font-bold tracking-widest uppercase text-[var(--ink-faint)]">Orders</p>
            <p className="mt-1 text-[13px] font-semibold text-[var(--mute)]">
              {summary ? `${summary.openOrders} open · ${summary.filledOrders} filled · ${summary.cancelledOrders} cancelled` : '—'}
            </p>
          </div>
        </div>
        {note && <p className="mt-5 text-[12px] text-[var(--ink-faint)]">{note}</p>}
      </section>

      <div className="grid gap-6 lg:grid-cols-3">
        <div className="lg:col-span-2 space-y-6">
          <Card title="Activity by instrument" description="From executed trades" action={<Button variant="ghost" size="sm" onClick={() => navigate('/markets')}>Explore Markets</Button>}>
            <PositionsTable instruments={instruments}/>
          </Card>
        </div>

        <div className="space-y-6">
          <Card title="Share of traded volume" description="By instrument">
            {instruments.length === 0 ? (<p className="py-4 text-center text-[13px] text-[var(--mute)]">No executed trades yet.</p>) : (<div className="space-y-4">
                {instruments.slice(0, 5).map((h) => {
                const percent = totalVolume > 0 ? (h.volume / totalVolume) * 100 : 0;
                return (<div key={h.symbol}>
                      <div className="mb-2 flex justify-between text-[13px]">
                        <span className="font-bold text-[var(--ink)] tracking-tight">{h.symbol}</span>
                        <span className="font-mono font-semibold text-[var(--mute)] tracking-tight">{percent.toFixed(1)}%</span>
                      </div>
                      <div className="h-2 w-full overflow-hidden rounded-full bg-[var(--bg2)] border border-[var(--line)]">
                        <div className="h-full rounded-full bg-gradient-to-r from-[var(--gold)] to-[var(--acc)]" style={{ width: `${percent}%` }}/>
                      </div>
                    </div>);
            })}
              </div>)}
          </Card>

          <Card title="Recent transactions" description="Latest executions">
            {!tradesLoaded ? (<div className="flex justify-center py-6"><LoadingSpinner /></div>) : recentTrades.length === 0 ? (<p className="py-4 text-center text-[13px] text-[var(--mute)]">No recent transactions.</p>) : (<div className="-mx-5 -mb-5">
                <Table dense>
                  <TableHeader>
                    <TableRow>
                      <TableHead className="px-5">Symbol</TableHead>
                      <TableHead className="px-5">Taker</TableHead>
                      <TableHead align="right" className="px-5">Amount</TableHead>
                      <TableHead align="right" className="px-5">Time</TableHead>
                    </TableRow>
                  </TableHeader>
                  <TableBody>
                    {recentTrades.map((trade) => (<TableRow key={trade.id}>
                        <TableCell className="px-5 font-semibold text-[var(--ink)]">{trade.symbol}</TableCell>
                        <TableCell className="px-5">
                          <Badge variant={trade.takerSide === 'buy' ? 'positive' : 'negative'}>{(trade.takerSide || '').toUpperCase()}</Badge>
                        </TableCell>
                        <TableCell align="right" mono className="px-5 text-[var(--ink)]">{formatCurrency(trade.price * trade.quantity)}</TableCell>
                        <TableCell align="right" mono className="px-5 text-[var(--mute)]">{formatTime(trade.executedAt)}</TableCell>
                      </TableRow>))}
                  </TableBody>
                </Table>
              </div>)}
          </Card>
        </div>
      </div>
    </div>);
}
