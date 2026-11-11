/**
 * Market Activity — market-wide activity overview.
 *
 * Shows most active instruments, recent trades across all symbols,
 * and market sentiment indicators.
 */
import { useState } from 'react';
import { useNavigate } from 'react-router-dom';
import { useAppSelector } from '../../app/store/hooks';
import { selectAllStocks, selectMostActive } from '../markets/marketSlice';
import { selectRecentTrades, selectTradesLoaded } from '../trading/trading/tradesSlice';
import { PageHeader } from '../../components/ui/PageHeader';
import { Card } from '../../components/ui/Card';
import { Badge } from '../../components/ui/Badge';
import { LoadingSpinner } from '../../components/ui/LoadingSpinner';
import { Table } from '../../components/ui/table/Table.jsx';
import { TableHeader } from '../../components/ui/table/TableHeader.jsx';
import { TableBody } from '../../components/ui/table/TableBody.jsx';
import { TableRow } from '../../components/ui/table/TableRow.jsx';
import { TableHead } from '../../components/ui/table/TableHead.jsx';
import { TableCell } from '../../components/ui/table/TableCell.jsx';
import { Tabs } from '../../components/ui/Tabs';
import { formatCurrency } from '../../utils/format/formatCurrency';
import { formatCompact } from '../../utils/format/formatCompact';
import { formatPercent } from '../../utils/format/formatPercent';
import { formatTime } from '../../utils/format/formatTime';

export default function MarketActivity() {
    const navigate = useNavigate();
    const [activityTab, setActivityTab] = useState('trades');
    const allStocks = useAppSelector(selectAllStocks);
    const mostActive = useAppSelector(selectMostActive);
    const recentTrades = useAppSelector(selectRecentTrades(30));
    const tradesLoaded = useAppSelector(selectTradesLoaded);
    const totalVolume = allStocks.reduce((acc, s) => acc + (s.volume || 0), 0);
    const advancing = allStocks.filter((s) => s.changePercent > 0).length;
    const declining = allStocks.filter((s) => s.changePercent < 0).length;
    const sentiment = advancing > declining ? 'Bullish' : declining > advancing ? 'Bearish' : 'Neutral';
    const sentimentColor = advancing > declining ? 'text-[var(--ok)]' : declining > advancing ? 'text-[var(--bad)]' : 'text-[var(--mute)]';
    return (<div className="space-y-6">
      <PageHeader title="Market Activity" description="Market-wide overview of trading activity and sentiment."/>

      <div className="grid gap-6 sm:grid-cols-2 lg:grid-cols-4">
        <Card>
          <div className="p-2">
            <p className="text-[11px] font-bold tracking-widest uppercase text-[var(--ink-faint)]">Simulator volume today</p>
            <p className="mt-1 font-mono text-[22px] font-bold tabular-nums tracking-tight text-[var(--ink)]">
              {formatCompact(totalVolume)}
            </p>
          </div>
        </Card>
        <Card>
          <div className="p-2">
            <p className="text-[11px] font-bold tracking-widest uppercase text-[var(--ink-faint)]">Advancing</p>
            <p className="mt-1 font-mono text-[22px] font-bold tabular-nums tracking-tight text-[var(--ok)]">
              {advancing}
            </p>
          </div>
        </Card>
        <Card>
          <div className="p-2">
            <p className="text-[11px] font-bold tracking-widest uppercase text-[var(--ink-faint)]">Declining</p>
            <p className="mt-1 font-mono text-[22px] font-bold tabular-nums tracking-tight text-[var(--bad)]">
              {declining}
            </p>
          </div>
        </Card>
        <Card>
          <div className="p-2">
            <p className="text-[11px] font-bold tracking-widest uppercase text-[var(--ink-faint)]">Sentiment</p>
            <p className={`mt-1 font-display text-[22px] font-bold tracking-tight ${sentimentColor}`}>
              {sentiment}
            </p>
          </div>
        </Card>
      </div>

      <div className="grid gap-6 lg:grid-cols-12">
        <div className="lg:col-span-5">
          <Card title="Most Active" description="Most shares executed in this simulator today">
            <div className="-mx-5 -mb-5">
              <Table dense>
                <TableHeader>
                  <TableRow>
                    <TableHead className="px-5">Symbol</TableHead>
                    <TableHead align="right" className="px-5">Price</TableHead>
                    <TableHead align="right" className="px-5">Volume</TableHead>
                    <TableHead align="right" className="px-5">% Change</TableHead>
                  </TableRow>
                </TableHeader>
                <TableBody>
                  {mostActive.map((stock) => (<TableRow key={stock.symbol} className="cursor-pointer" onClick={() => navigate(`/instrument/${stock.symbol}`)}>
                      <TableCell className="px-5">
                        <span className="font-semibold text-[var(--ink)]">{stock.symbol}</span>
                      </TableCell>
                      <TableCell align="right" mono className="px-5">
                        {formatCurrency(stock.price)}
                      </TableCell>
                      <TableCell align="right" mono className="px-5 text-[var(--mute)]">
                        {formatCompact(stock.volume)}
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

        <div className="lg:col-span-7">
          <Card title="Activity Feed" description="Recent market-wide executions">
            <div className="mb-3">
              <Tabs value={activityTab} onChange={setActivityTab} tabs={[
            { value: 'trades', label: 'All Trades' },
            { value: 'buys', label: 'Buyer-initiated' },
            { value: 'sells', label: 'Seller-initiated' },
        ]}/>
            </div>
            {!tradesLoaded ? (<div className="flex justify-center py-8"><LoadingSpinner /></div>) : recentTrades.length === 0 ? (<p className="py-6 text-center text-[13px] text-[var(--mute)]">No trades executed yet.</p>) : (<div className="-mx-5 -mb-5">
              <Table dense>
                <TableHeader>
                  <TableRow>
                    <TableHead className="px-5">Taker</TableHead>
                    <TableHead className="px-5">Symbol</TableHead>
                    <TableHead align="right" className="px-5">Price</TableHead>
                    <TableHead align="right" className="px-5">Qty</TableHead>
                    <TableHead align="right" className="px-5">Time</TableHead>
                  </TableRow>
                </TableHeader>
                <TableBody>
                  {recentTrades
            .filter((t) => {
            if (activityTab === 'buys')
                return t.takerSide === 'buy';
            if (activityTab === 'sells')
                return t.takerSide === 'sell';
            return true;
        })
            .map((t) => (<TableRow key={t.id}>
                        <TableCell className="px-5">
                          <Badge variant={t.takerSide === 'buy' ? 'positive' : 'negative'}>
                            {(t.takerSide || '').toUpperCase()}
                          </Badge>
                        </TableCell>
                        <TableCell className="px-5 font-semibold text-[var(--ink)]">{t.symbol}</TableCell>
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
