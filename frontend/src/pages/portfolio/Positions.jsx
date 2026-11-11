/**
 * Positions page — executed activity per instrument (no account model).
 */
import { useEffect } from 'react';
import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { fetchPortfolio, selectPortfolioSummary, selectPortfolioInstruments } from './portfolioSlice';
import { PositionsTable } from './components/PositionsTable';
import { PageHeader } from '../../components/ui/PageHeader';
import { Card } from '../../components/ui/Card';
import { LoadingSpinner } from '../../components/ui/LoadingSpinner';
import { formatCurrency } from '../../utils/format/formatCurrency';

export default function Positions() {
    const dispatch = useAppDispatch();
    const summary = useAppSelector(selectPortfolioSummary);
    const instruments = useAppSelector(selectPortfolioInstruments);
    const { isLoading, error, note } = useAppSelector((s) => s.portfolio);
    const tradeCount = useAppSelector((s) => s.trades.ids.length);

    // Reload when a new trade arrives so the totals stay consistent with the database.
    useEffect(() => {
        dispatch(fetchPortfolio());
    }, [dispatch, tradeCount]);

    return (<div className="space-y-6">
      <PageHeader title="Positions" description="Executed activity per instrument."/>
      {error && <p role="alert" className="text-[13px] text-[var(--bad)]">Could not load activity: {error}</p>}

      <div className="grid gap-6 sm:grid-cols-3">
        {[['Trades executed', summary ? summary.tradeCount.toLocaleString() : '—'],
          ['Shares traded', summary ? summary.volume.toLocaleString() : '—'],
          ['Notional traded', summary ? formatCurrency(summary.notional) : '—']].map(([label, value]) => (<Card key={label}>
            <div className="p-2">
              <p className="text-[11px] font-bold tracking-widest uppercase text-[var(--ink-faint)]">{label}</p>
              <p className="mt-1 font-mono text-[22px] font-bold tabular-nums tracking-tight text-[var(--ink)]">{value}</p>
            </div>
          </Card>))}
      </div>

      <Card title="Activity by instrument" description={note || undefined}>
        {isLoading && !summary ? (<div className="flex justify-center py-10"><LoadingSpinner /></div>) : (<PositionsTable instruments={instruments}/>)}
      </Card>
    </div>);
}
