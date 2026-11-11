import { useMemo } from 'react';
import { useNavigate } from 'react-router-dom';
import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { selectWatchlistSymbols, removeFromWatchlist } from './watchlistSlice';
import { selectAllStocks, selectSymbol } from '../markets/marketSlice';
import { PageHeader } from '../../components/ui/PageHeader';
import { Card } from '../../components/ui/Card';
import { Button } from '../../components/ui/Button';
import { AlertsCard } from '../alerts/components/AlertsCard';
import { formatCurrency } from '../../utils/format/formatCurrency';
import { formatPercent } from '../../utils/format/formatPercent';
export default function Watchlist() {
    const navigate = useNavigate();
    const dispatch = useAppDispatch();
    const watchlistSymbols = useAppSelector(selectWatchlistSymbols);
    const allStocks = useAppSelector(selectAllStocks);
    const watchedStocks = useMemo(() => {
        return watchlistSymbols
            .map(symbol => allStocks.find(s => s.symbol === symbol))
            .filter((s) => s != null);
    }, [watchlistSymbols, allStocks]);
    const handleRowClick = (symbol) => {
        dispatch(selectSymbol(symbol));
        navigate(`/trading?symbol=${symbol}`);
    };
    const handleRemove = (e, symbol) => {
        e.stopPropagation();
        dispatch(removeFromWatchlist(symbol));
    };
    return (<div className="space-y-6">
      <PageHeader title="Watchlist" description="Monitor your favorite instruments in real-time."/>

      {watchedStocks.length === 0 ? (<Card>
          <div className="flex flex-col items-center justify-center py-12 text-center">
            <div className="mb-4 flex h-16 w-16 items-center justify-center rounded-full bg-[var(--bg2)] text-2xl">
              👀
            </div>
            <h3 className="mb-2 font-display text-lg font-bold text-[var(--ink)]">Your watchlist is empty</h3>
            <p className="mb-6 max-w-sm text-sm text-[var(--mute)]">
              Keep track of instruments you're interested in by starring them on the Markets page.
            </p>
            <Button onClick={() => navigate('/markets')}>Explore Markets</Button>
          </div>
        </Card>) : (<div className="grid gap-4 sm:grid-cols-2 lg:grid-cols-3 xl:grid-cols-4">
          {watchedStocks.map((stock) => {
                const isPositive = (stock.changePercent ?? 0) >= 0;
                return (<div key={stock.symbol} onClick={() => handleRowClick(stock.symbol)} className="group relative cursor-pointer overflow-hidden rounded-2xl border border-[var(--line)] bg-[var(--card)] p-5 shadow-[var(--shadow)] transition-all duration-200 hover:border-[var(--gold)] hover:-translate-y-0.5 card-accent">
                <div className="mb-4 flex items-start justify-between">
                  <div>
                    <h3 className="font-display text-[18px] font-bold tracking-tight text-[var(--ink)] group-hover:text-[var(--gold)] transition-colors">
                      {stock.symbol}
                    </h3>
                    <p className="text-[12px] font-medium text-[var(--mute)] truncate max-w-[140px]">
                      {stock.name}
                    </p>
                  </div>
                  <button onClick={(e) => handleRemove(e, stock.symbol)} className="flex h-8 w-8 items-center justify-center rounded-[10px] border border-[var(--line)] text-[var(--ink-faint)] opacity-0 transition-all hover:border-[var(--bad)] hover:text-[var(--bad)] group-hover:opacity-100">
                    <svg className="h-4 w-4" fill="none" viewBox="0 0 24 24" stroke="currentColor">
                      <path strokeLinecap="round" strokeLinejoin="round" strokeWidth={2} d="M6 18L18 6M6 6l12 12"/>
                    </svg>
                  </button>
                </div>

                <div className="flex items-end justify-between">
                  <div className="font-mono text-[24px] font-bold tabular-nums tracking-tight text-[var(--ink)]">
                    {formatCurrency(stock.price)}
                  </div>
                  <div className="text-right">
                    <div className={`font-mono text-[13px] font-bold tabular-nums tracking-tight ${isPositive ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>
                      {stock.change == null ? '—' : `${isPositive ? '+' : ''}${formatCurrency(stock.change)}`}
                    </div>
                    <div className={`font-mono text-[11px] font-bold tabular-nums tracking-tight ${isPositive ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>
                      ({formatPercent(stock.changePercent)})
                    </div>
                  </div>
                </div>

                <div className={`absolute -bottom-10 -right-10 h-32 w-32 rounded-full blur-[40px] transition-opacity duration-500 ${isPositive ? 'bg-[var(--ok)]/15 group-hover:bg-[var(--ok)]/25' : 'bg-[var(--bad)]/15 group-hover:bg-[var(--bad)]/25'}`}/>
              </div>);
            })}
        </div>)}
      <AlertsCard />
    </div>);
}
