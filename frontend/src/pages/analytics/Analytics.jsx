/**
 * Analytics page — statistics computed from executed trades in the database.
 */
import { useMemo, useState } from 'react';
import { useAppSelector } from '../../app/store/hooks';
import { selectAllTrades, selectTradesLoaded } from '../trading/trading/tradesSlice';
import { PageHeader } from '../../components/ui/PageHeader';
import { Card } from '../../components/ui/Card';
import { LoadingSpinner } from '../../components/ui/LoadingSpinner';
import { PriceSeriesChart } from '../../components/ui/PriceSeriesChart';
import { formatCurrency } from '../../utils/format/formatCurrency';

export default function Analytics() {
    const trades = useAppSelector(selectAllTrades);
    const loaded = useAppSelector(selectTradesLoaded);
    const [chosenSymbol, setChosenSymbol] = useState(null);

    const stats = useMemo(() => {
        const bySymbol = {};
        let notional = 0;
        let buyNotional = 0;
        let sellNotional = 0;
        let shares = 0;
        let largest = null;
        for (const t of trades) {
            const value = t.price * t.quantity;
            notional += value;
            shares += t.quantity;
            if (!largest || t.quantity > largest.quantity) largest = t;
            if (t.takerSide === 'buy') buyNotional += value;
            else sellNotional += value;
            bySymbol[t.symbol] = (bySymbol[t.symbol] || 0) + 1;
        }
        const symbols = Object.keys(bySymbol).sort((a, b) => bySymbol[b] - bySymbol[a]);
        return { notional, buyNotional, sellNotional, symbols, shares, largest };
    }, [trades]);

    const symbol = chosenSymbol && stats.symbols.includes(chosenSymbol) ? chosenSymbol : stats.symbols[0];
    // Trades arrive newest-first; the chart wants oldest-first.
    const series = useMemo(() => trades
        .filter((t) => t.symbol === symbol)
        .map((t) => ({ time: Date.parse(t.executedAt), price: t.price }))
        .reverse(), [trades, symbol]);

    const cards = [
        ['Total trades', trades.length.toLocaleString()],
        ['Notional traded', formatCurrency(stats.notional)],
        ['Buyer-initiated', formatCurrency(stats.buyNotional)],
        ['Seller-initiated', formatCurrency(stats.sellNotional)],
        ['VWAP (all trades)', stats.shares > 0 ? formatCurrency(stats.notional / stats.shares) : '—'],
        ['Average trade size', trades.length > 0 ? `${Math.round(stats.shares / trades.length).toLocaleString()} sh` : '—'],
        ['Largest trade', stats.largest ? `${stats.largest.quantity.toLocaleString()} ${stats.largest.symbol}` : '—'],
        ['Buyer-initiated share', stats.notional > 0 ? `${((stats.buyNotional / stats.notional) * 100).toFixed(1)}%` : '—'],
    ];

    return (<div className="space-y-6">
      <PageHeader title="Trading Analytics" description="Statistics computed from executed trades stored in the database."/>

      {!loaded ? (<div className="flex justify-center py-16"><LoadingSpinner /></div>) : (<>
        <div className="grid gap-6 sm:grid-cols-2 lg:grid-cols-4">
          {cards.map(([label, value], i) => (<Card key={label} className="!bg-gradient-to-br from-[var(--card)] via-[var(--card2)] to-[var(--bg2)]">
              <div className="p-2">
                <p className="text-[11px] font-bold tracking-widest uppercase text-[var(--ink-faint)]">{label}</p>
                <p className="mt-1 font-mono text-[26px] font-bold tabular-nums tracking-tight text-[var(--ink)]">{value}</p>
              </div>
            </Card>))}
        </div>

        <Card title={symbol ? `Executed prices — ${symbol}` : 'Executed prices'} description="One point per executed trade" className="!bg-gradient-to-br from-[var(--card)] to-[var(--bg2)]">
          {stats.symbols.length > 1 && (<div className="mb-4 flex flex-wrap gap-1">
              {stats.symbols.map((s) => (<button key={s} onClick={() => setChosenSymbol(s)} className={`rounded-lg px-3 py-1.5 text-[12px] font-semibold transition-all ${s === symbol ? 'bg-[var(--gold)] text-[#1a1405]' : 'border border-[var(--line)] text-[var(--mute)] hover:text-[var(--ink)]'}`}>{s}</button>))}
            </div>)}
          <div className="h-[400px]">
            <PriceSeriesChart symbol={symbol || ''} series={series} height={400}/>
          </div>
        </Card>
      </>)}
    </div>);
}
