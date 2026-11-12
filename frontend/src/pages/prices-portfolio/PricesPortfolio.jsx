import { useCallback, useEffect, useRef, useState } from 'react';
import { useAppSelector } from '../../app/store/hooks';
import { selectAllStocks } from '../markets/marketSlice';
import { getPortfolioAccount, getPnlHistory } from '../../api/portfolio/portfolio.api';
import { getFxRates } from '../../api/fx/fx.api';
import { addDemoFunds } from '../../api/portfolio/funds.api';
import { PageHeader } from '../../components/ui/PageHeader';
import { Card } from '../../components/ui/Card';
import { Button } from '../../components/ui/Button';
import { Modal } from '../../components/ui/Modal';
import { Input } from '../../components/ui/Input';
import { LoadingSpinner } from '../../components/ui/LoadingSpinner';
import { EmptyState } from '../../components/ui/EmptyState';
import { BalanceReconciliation } from '../../components/portfolio/BalanceReconciliation';

import { Tabs } from '../../components/ui/Tabs';
import { formatCurrency } from '../../utils/format/formatCurrency';
import { formatDateTime } from '../../utils/format/formatDateTime';

const CURRENCIES = ['USD', 'EUR', 'GBP', 'PKR'];

export default function PricesPortfolio() {
    const stocks = useAppSelector(selectAllStocks);
    const stockBySymbol = new Map(stocks.map((s) => [s.symbol, s]));

    const [tab, setTab] = useState('portfolio');
    const [displayCurrency, setDisplayCurrency] = useState('USD');
    const [currencyOpen, setCurrencyOpen] = useState(false);
    const currencyRef = useRef(null);
    const [account, setAccount] = useState(null);
    const [error, setError] = useState('');
    const [fundAmount, setFundAmount] = useState('1000');
    const [pnl, setPnl] = useState(null);
    const [pnlLoading, setPnlLoading] = useState(false);

    const [selectedStockState, setSelectedStockState] = useState('');
    const selectedStock = selectedStockState || (stocks[0]?.symbol ?? '');
    const [stockOpen, setStockOpen] = useState(false);
    const stockRef = useRef(null);
    const [rates, setRates] = useState(null);

    const load = useCallback(async () => {
        try {
            const data = await getPortfolioAccount(displayCurrency);
            setAccount(data);
            setError('');
        } catch (e) {
            setError(e.message || 'Failed to load portfolio');
        }
    }, [displayCurrency]);

    const loadPnl = useCallback(async () => {
        setPnlLoading(true);
        try {
            const [accountData, pnlData] = await Promise.all([
                getPortfolioAccount(displayCurrency),
                getPnlHistory(200),
            ]);
            setAccount(accountData);
            setPnl(pnlData);
            setError('');
        } catch (e) {
            setError(e.message || 'Failed to load P&L history');
        } finally {
            setPnlLoading(false);
        }
    }, [displayCurrency]);

    // oxlint-disable-next-line react(set-state-in-effect)
    useEffect(() => { load(); }, [load]);

    function handleTabChange(next) {
        setTab(next);
        if (next === 'pnl') loadPnl();
    }

    useEffect(() => {
        function handleClick(e) {
            if (currencyRef.current && !currencyRef.current.contains(e.target)) setCurrencyOpen(false);
            if (stockRef.current && !stockRef.current.contains(e.target)) setStockOpen(false);
        }
        document.addEventListener('mousedown', handleClick);
        return () => document.removeEventListener('mousedown', handleClick);
    }, []);

    useEffect(() => {
        getFxRates('USD').then(setRates).catch(() => setRates(null));
    }, [displayCurrency]);

    async function handleAddFunds() {
        try {
            await addDemoFunds(Number(fundAmount) || 0);
            await load();
        } catch (e) {
            setError(e.message || 'Failed to add funds');
        }
    }

    const stock = stockBySymbol.get(selectedStock);
    const stockCurrency = stock?.currency || 'USD';
    const stockPrice = stock?.price;
    const rate = rates?.rates?.[displayCurrency] && rates?.rates?.[stockCurrency]
        ? rates.rates[displayCurrency] / rates.rates[stockCurrency]
        : null;
    const convertedPrice = rate != null && stockPrice != null ? stockPrice * rate : null;

    const pnlEntries = pnl?.entries ?? [];
    const pnlSummary = pnl?.summary ?? {};
    const pnlSymbols = pnl?.symbols ?? [];
    const totalRealized = Number(pnlSummary.realizedPnl ?? 0);
    // entries arrive newest-first; cumulative for a row = total realized minus
    // the P&L of every sell newer than it (so the window stays correct even
    // when the table is truncated to the most recent 200 sells).
    const cumulativeById = new Map();
    let newerPnl = 0;
    pnlEntries.forEach((entry) => {
        cumulativeById.set(entry.id, totalRealized - newerPnl);
        newerPnl += Number(entry.realizedPnl) || 0;
    });
    const wins = Number(pnlSummary.wins || 0);
    const losses = Number(pnlSummary.losses || 0);
    const flat = Number(pnlSummary.flat || 0);
    const decided = wins + losses;
    const winRate = decided > 0
        ? Number(pnlSummary.winRate ?? (wins / decided) * 100)
        : 0;
    const profitFactor = Number(pnlSummary.profitFactor ?? 0);
    const hasLosses = Number(pnlSummary.grossLoss ?? 0) < 0;
    const profitFactorLabel = hasLosses
        ? profitFactor.toFixed(2)
        : (Number(pnlSummary.grossProfit ?? 0) > 0 ? '∞' : '—');
    const holdingsValue = (account?.holdings || []).reduce((sum, h) => sum + Number(h.marketValue || 0), 0);
    const maxSymbolPnl = pnlSymbols.reduce(
        (max, s) => Math.max(max, Math.abs(Number(s.realizedPnl) || 0)),
        0
    );

    return (
        <div className="space-y-6">
            <PageHeader title="Prices & Portfolio" description="Live prices, virtual demo balance, holdings and P&L." />

            <Tabs value={tab} onChange={handleTabChange} tabs={[
                { value: 'portfolio', label: 'Portfolio & funds' },
                { value: 'pnl', label: 'P&L history' },
                { value: 'stock', label: 'Stock currency check' },
                { value: 'prices', label: 'Live prices' },
            ]} />

            <Modal isOpen={Boolean(error)} onClose={() => setError('')} title="Error">
                <p className="text-[13px] text-[var(--bad)]">{error}</p>
            </Modal>

            {tab === 'portfolio' && (
                <>
                    <Card title="Add funds" description="Increase your virtual demo balance" className="overflow-visible">
                        <div className="flex flex-col gap-3">
                            <Input label="Amount (price)" type="number" value={fundAmount} onChange={(e) => setFundAmount(e.target.value)} placeholder="Enter amount" />
                            <div className="flex flex-col gap-1.5" ref={currencyRef}>
                            <label className="text-[12.5px] font-medium text-[var(--ink-soft)]">Currency</label>
                            <div className="relative">
                                <button type="button" onClick={() => setCurrencyOpen((o) => !o)}
                                    className="flex h-11 w-full items-center justify-between rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] px-4 text-[14px] text-[var(--ink)] transition-all hover:border-[var(--edge-strong)] focus:border-[var(--gold)] focus:outline-none focus:ring-[3px] focus:ring-[rgba(226,192,122,0.18)]">
                                    <span>{displayCurrency}</span>
                                    <svg className="h-4 w-4 text-[var(--ink-faint)]" fill="none" viewBox="0 0 24 24" strokeWidth={1.8} stroke="currentColor"><path strokeLinecap="round" strokeLinejoin="round" d="m19.5 8.25-7.5 7.5-7.5-7.5"/></svg>
                                </button>
                                {currencyOpen && (
                                    <div className="absolute z-50 mt-1 max-h-40 w-full overflow-y-auto rounded-[10px] border border-[var(--line)] bg-[var(--card)] shadow-lg">
                                        {CURRENCIES.map((c) => (
                                            <button key={c} type="button" onClick={() => { setDisplayCurrency(c); setCurrencyOpen(false); }}
                                                className={`block w-full px-4 py-2 text-left text-[13px] transition-colors ${c === displayCurrency ? 'bg-[var(--gold)] text-[#1a1405]' : 'text-[var(--ink)] hover:bg-[var(--bg2)]'}`}>
                                                {c}
                                            </button>
                                        ))}
                                    </div>
                                )}
                            </div>
                        </div>
                    </div>
                    </Card>
                    <div className="flex justify-end">
                        <Button size="sm" onClick={handleAddFunds}>Add funds</Button>
                    </div>

                    {account && (
                        <div className="grid gap-4 sm:grid-cols-2 lg:grid-cols-5">
                            <Card title="Cash balance"><p className="font-mono text-[18px] font-bold">{formatCurrency(account.cashBalance)}</p></Card>
                            <Card title="Holdings value"><p className="font-mono text-[18px] font-bold">{formatCurrency(holdingsValue)}</p></Card>
                            <Card title="Total value"><p className="font-mono text-[18px] font-bold">{formatCurrency(account.totalValue)}</p></Card>
                            <Card title="Unrealized P&L"><p className={`font-mono text-[18px] font-bold ${(account.totalUnrealizedPnl ?? 0) >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(account.totalUnrealizedPnl)}</p></Card>
                            <Card title="Realized P&L"><p className={`font-mono text-[18px] font-bold ${(account.realizedPnl ?? 0) >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(account.realizedPnl)}</p></Card>
                        </div>
                    )}

                    {account?.holdings?.length > 0 && (
                        <Card title="Holdings" description="Unrealized P&L updates with live prices">
                            <div className="overflow-x-auto">
                                <table className="w-full text-[12px]">
                                    <thead><tr className="text-left text-[var(--mute)]"><th className="py-2">Symbol</th><th>Qty</th><th>Entry price</th><th>TP</th><th>SL</th><th>Market price</th><th>Unrealized P&L</th></tr></thead>
                                    <tbody>
                                        {account.holdings.map((h) => {
                                            const live = stockBySymbol.get(h.symbol);
                                            const livePrice = live?.price ?? h.marketPrice;
                                            const ratio = h.marketPrice ? livePrice / h.marketPrice : 1;
                                            const liveMarketValue = h.marketValue * ratio;
                                            const livePnl = h.unrealizedPnl + (liveMarketValue - h.marketValue);
                                            return (
                                                <tr key={h.symbol} className="border-t border-[var(--line)]">
                                                    <td className="py-2 font-semibold">{h.symbol} <span className="text-[var(--mute)]">({h.currency})</span></td>
                                                    <td className="font-mono">{h.quantity}</td>
                                                    <td className="font-mono">{formatCurrency(h.avgPrice)}</td>
                                                    <td className="font-mono">{h.takeProfit ? formatCurrency(h.takeProfit) : '—'}</td>
                                                    <td className="font-mono">{h.stopLoss ? formatCurrency(h.stopLoss) : '—'}</td>
                                                    <td className="font-mono">{formatCurrency(livePrice)}</td>
                                                    <td className={`font-mono ${(livePnl ?? 0) >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(livePnl)}</td>
                                                </tr>
                                            );
                                        })}
                                    </tbody>
                                </table>
                            </div>
                        </Card>
                    )}
                </>
            )}

            {tab === 'pnl' && (
                <div className="space-y-6">
                    <Card
                        title="P&L summary"
                        description="P&L is tracked separately from cash. It is not deducted from your balance — only buys, sells and deposits change cash."
                    >
                        <div className="grid gap-3 sm:grid-cols-2 lg:grid-cols-4">
                            <div className="rounded-xl border border-[var(--line)] bg-[var(--bg2)] p-4">
                                <p className="text-[11px] font-semibold uppercase tracking-wide text-[var(--mute)]">Unrealized (open)</p>
                                <p className={`mt-1 font-mono text-[18px] font-bold tabular-nums ${(account?.totalUnrealizedPnl ?? 0) >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(account?.totalUnrealizedPnl)}</p>
                                <p className="mt-1 text-[11px] text-[var(--mute)]">Open positions marked to market</p>
                            </div>
                            <div className="rounded-xl border border-[var(--line)] bg-[var(--bg2)] p-4">
                                <p className="text-[11px] font-semibold uppercase tracking-wide text-[var(--mute)]">Realized (closed)</p>
                                <p className={`mt-1 font-mono text-[18px] font-bold tabular-nums ${(pnlSummary.realizedPnl ?? 0) >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(pnlSummary.realizedPnl ?? 0)}</p>
                                <p className="mt-1 text-[11px] text-[var(--mute)]">Booked by sells, all time</p>
                            </div>
                            <div className="rounded-xl border border-[var(--line)] bg-[var(--bg2)] p-4">
                                <p className="text-[11px] font-semibold uppercase tracking-wide text-[var(--mute)]">Win rate</p>
                                <div className="mt-1 flex items-baseline gap-2">
                                    <p className="font-mono text-[18px] font-bold tabular-nums text-[var(--ink)]">{winRate.toFixed(1)}%</p>
                                    <p className="text-[11px] text-[var(--mute)]">of {decided} decided</p>
                                </div>
                                <div className="mt-2 h-1.5 overflow-hidden rounded-full bg-[var(--card2)]">
                                    <div className="h-full bg-[var(--ok)] transition-all" style={{ width: `${Math.min(100, Math.max(0, winRate))}%` }} />
                                </div>
                                <p className="mt-1 text-[11px] text-[var(--mute)]">{wins} wins · {losses} losses · {flat} break-even</p>
                            </div>
                            <div className="rounded-xl border border-[var(--line)] bg-[var(--bg2)] p-4">
                                <p className="text-[11px] font-semibold uppercase tracking-wide text-[var(--mute)]">Closed sells</p>
                                <p className="mt-1 font-mono text-[18px] font-bold tabular-nums text-[var(--ink)]">{pnlSummary.closedTrades || 0}</p>
                                <p className="mt-1 text-[11px] text-[var(--mute)]">{wins} won · {losses} lost · {flat} flat</p>
                            </div>
                        </div>
                        <div className="mt-4 grid gap-2 text-[12px] sm:grid-cols-2 lg:grid-cols-4">
                            <div className="flex items-center justify-between rounded-lg border border-[var(--line)] px-3 py-2">
                                <span className="text-[var(--mute)]">Gross profit</span>
                                <span className="font-mono tabular-nums text-[var(--ok)]">{formatCurrency(pnlSummary.grossProfit ?? 0)}</span>
                            </div>
                            <div className="flex items-center justify-between rounded-lg border border-[var(--line)] px-3 py-2">
                                <span className="text-[var(--mute)]">Gross loss</span>
                                <span className="font-mono tabular-nums text-[var(--bad)]">{formatCurrency(pnlSummary.grossLoss ?? 0)}</span>
                            </div>
                            <div className="flex items-center justify-between rounded-lg border border-[var(--line)] px-3 py-2">
                                <span className="text-[var(--mute)]">Avg win / avg loss</span>
                                <span className="font-mono tabular-nums text-[var(--ink)]">{formatCurrency(pnlSummary.avgWin ?? 0)} / {formatCurrency(pnlSummary.avgLoss ?? 0)}</span>
                            </div>
                            <div className="flex items-center justify-between rounded-lg border border-[var(--line)] px-3 py-2">
                                <span className="text-[var(--mute)]">Profit factor</span>
                                <span className="font-mono tabular-nums text-[var(--ink)]">{profitFactorLabel}</span>
                            </div>
                            <div className="flex items-center justify-between rounded-lg border border-[var(--line)] px-3 py-2">
                                <span className="text-[var(--mute)]">Best trade</span>
                                <span className="font-mono tabular-nums text-[var(--ok)]">{formatCurrency(pnlSummary.bestTrade ?? 0)}</span>
                            </div>
                            <div className="flex items-center justify-between rounded-lg border border-[var(--line)] px-3 py-2">
                                <span className="text-[var(--mute)]">Worst trade</span>
                                <span className="font-mono tabular-nums text-[var(--bad)]">{formatCurrency(pnlSummary.worstTrade ?? 0)}</span>
                            </div>
                            <div className="flex items-center justify-between rounded-lg border border-[var(--line)] px-3 py-2">
                                <span className="text-[var(--mute)]">Net realized</span>
                                <span className={`font-mono tabular-nums ${(pnlSummary.realizedPnl ?? 0) >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(pnlSummary.realizedPnl ?? 0)}</span>
                            </div>
                            <div className="flex items-center justify-between rounded-lg border border-[var(--line)] px-3 py-2">
                                <span className="text-[var(--mute)]">Unrealized + realized</span>
                                <span className={`font-mono tabular-nums ${(totalRealized + (account?.totalUnrealizedPnl ?? 0)) >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(totalRealized + (account?.totalUnrealizedPnl ?? 0))}</span>
                            </div>
                        </div>
                    </Card>

                    <Card
                        title="Realized P&L by symbol"
                        description="All-time realized P&L grouped by instrument, best performer first."
                    >
                        {pnlSymbols.length === 0 ? (
                            <EmptyState
                                title="No realized P&L yet"
                                description="Sell part or all of a position to book a realized profit or loss."
                            />
                        ) : (
                            <div className="space-y-2">
                                {pnlSymbols.map((s) => {
                                    const value = Number(s.realizedPnl) || 0;
                                    const width = maxSymbolPnl > 0
                                        ? Math.min(100, (Math.abs(value) / maxSymbolPnl) * 100)
                                        : 0;
                                    const decided = Number(s.wins || 0) + Number(s.losses || 0);
                                    const symWinRate = decided > 0
                                        ? (Number(s.wins || 0) / decided) * 100
                                        : 0;
                                    return (
                                        <div key={s.symbol} className="rounded-xl border border-[var(--line)] bg-[var(--bg2)] p-3">
                                            <div className="flex items-center justify-between gap-3">
                                                <div className="min-w-0">
                                                    <p className="text-[13px] font-semibold text-[var(--ink)]">{s.symbol}</p>
                                                    <p className="text-[11px] text-[var(--mute)]">
                                                        {s.sells} sell{s.sells === 1 ? '' : 's'} · {s.wins} won · {s.losses} lost · {symWinRate.toFixed(0)}% win rate
                                                    </p>
                                                </div>
                                                <p className={`font-mono font-bold tabular-nums ${value >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>
                                                    {formatCurrency(value)}
                                                </p>
                                            </div>
                                            <div className="mt-2 h-1.5 overflow-hidden rounded-full bg-[var(--card2)]">
                                                <div
                                                    className={`h-full ${value >= 0 ? 'bg-[var(--ok)]' : 'bg-[var(--bad)]'}`}
                                                    style={{ width: `${width}%` }}
                                                />
                                            </div>
                                        </div>
                                    );
                                })}
                            </div>
                        )}
                    </Card>

                    <Card
                        title="Equity reconciliation"
                        description="Live bridge showing where unrealized and realized P&L already sit"
                    >
                        <BalanceReconciliation
                            account={account}
                            cashBalance={account?.cashBalance ?? 0}
                            holdingsValue={holdingsValue}
                            unrealizedPnl={account?.totalUnrealizedPnl ?? 0}
                        />
                    </Card>

                    <Card
                        title="Realized P&L history"
                        description="Every sell that closed or reduced a position, newest first."
                        action={<Button size="sm" variant="ghost" onClick={loadPnl} loading={pnlLoading}>Refresh</Button>}
                    >
                        {pnlLoading && pnlEntries.length === 0 ? (
                            <div className="flex justify-center py-12"><LoadingSpinner /></div>
                        ) : pnlEntries.length === 0 ? (
                            <EmptyState
                                title="No realized P&L yet"
                                description="Sell part or all of a position to book a realized profit or loss. Unrealized P&L is shown above while the position stays open."
                            />
                        ) : (
                            <div className="overflow-x-auto">
                                <table className="w-full text-[12px]">
                                    <thead>
                                        <tr className="text-left text-[var(--mute)]">
                                            <th className="py-2 pr-4">Time</th>
                                            <th className="pr-4">Symbol</th>
                                            <th className="pr-4">Result</th>
                                            <th className="pr-4 text-right">Qty</th>
                                            <th className="pr-4 text-right">Exit price</th>
                                            <th className="pr-4 text-right">Realized P&L</th>
                                            <th className="text-right">Cumulative</th>
                                        </tr>
                                    </thead>
                                    <tbody>
                                        {pnlEntries.map((entry) => {
                                            const pnlValue = Number(entry.realizedPnl) || 0;
                                            const cumulative = cumulativeById.get(entry.id) ?? 0;
                                            const result = pnlValue > 0 ? 'Win' : pnlValue < 0 ? 'Loss' : 'Flat';
                                            const resultClass = pnlValue > 0
                                                ? 'bg-[var(--ok)]/15 text-[var(--ok)]'
                                                : pnlValue < 0
                                                    ? 'bg-[var(--bad)]/15 text-[var(--bad)]'
                                                    : 'bg-[var(--card2)] text-[var(--mute)]';
                                            return (
                                                <tr key={entry.id} className="border-t border-[var(--line)]">
                                                    <td className="py-2 pr-4 font-mono text-[var(--mute)]">{formatDateTime(entry.executedAt)}</td>
                                                    <td className="pr-4 font-semibold text-[var(--ink)]">{entry.symbol}</td>
                                                    <td className="pr-4">
                                                        <span className={`inline-flex rounded-full px-2 py-0.5 text-[10.5px] font-semibold ${resultClass}`}>{result}</span>
                                                    </td>
                                                    <td className="pr-4 text-right font-mono tabular-nums text-[var(--ink)]">{Number(entry.quantity).toLocaleString()}</td>
                                                    <td className="pr-4 text-right font-mono tabular-nums text-[var(--ink)]">{formatCurrency(entry.price)}</td>
                                                    <td className={`pr-4 text-right font-mono font-semibold tabular-nums ${pnlValue >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(pnlValue)}</td>
                                                    <td className={`text-right font-mono tabular-nums ${cumulative >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>{formatCurrency(cumulative)}</td>
                                                </tr>
                                            );
                                        })}
                                    </tbody>
                                </table>
                            </div>
                        )}
                    </Card>
                </div>
            )}

            {tab === 'prices' && (
                <Card title="Live prices" description="Real-time market data">
                    <div className="overflow-x-auto">
                        <table className="w-full text-[12px]">
                            <thead><tr className="text-left text-[var(--mute)]"><th className="py-2">Symbol</th><th>Price</th><th>Currency</th></tr></thead>
                            <tbody>
                                {stocks.map((s) => (
                                    <tr key={s.symbol} className="border-t border-[var(--line)]">
                                        <td className="py-2 font-semibold">{s.symbol}</td>
                                        <td className="font-mono">{formatCurrency(s.price)}</td>
                                        <td>{s.currency || 'USD'}</td>
                                    </tr>
                                ))}
                            </tbody>
                        </table>
                    </div>
                </Card>
            )}

            {tab === 'stock' && (
                <Card title="Stock currency check" description="Original instrument currency vs selected display currency">
                    <div className="space-y-4">
                        <div className="flex flex-col gap-1.5" ref={stockRef}>
                            <label className="text-[12.5px] font-medium text-[var(--ink-soft)]">Select stock</label>
                            <div className="relative">
                                <button type="button" onClick={() => setStockOpen((o) => !o)}
                                    className="flex h-11 w-full items-center justify-between rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] px-4 text-[14px] text-[var(--ink)] transition-all hover:border-[var(--edge-strong)] focus:border-[var(--gold)] focus:outline-none focus:ring-[3px] focus:ring-[rgba(226,192,122,0.18)]">
                                    <span>{selectedStock}</span>
                                    <svg className="h-4 w-4 text-[var(--ink-faint)]" fill="none" viewBox="0 0 24 24" strokeWidth={1.8} stroke="currentColor"><path strokeLinecap="round" strokeLinejoin="round" d="m19.5 8.25-7.5 7.5-7.5-7.5"/></svg>
                                </button>
                                {stockOpen && (
                                    <div className="absolute z-50 mt-1 max-h-40 w-full overflow-y-auto rounded-[10px] border border-[var(--line)] bg-[var(--card)] shadow-lg">
                                        {stocks.map((s) => (
                                            <button key={s.symbol} type="button" onClick={() => { setSelectedStockState(s.symbol); setStockOpen(false); }}
                                                className={`block w-full px-4 py-2 text-left text-[13px] transition-colors ${s.symbol === selectedStock ? 'bg-[var(--gold)] text-[#1a1405]' : 'text-[var(--ink)] hover:bg-[var(--bg2)]'}`}>
                                                {s.symbol}
                                            </button>
                                        ))}
                                    </div>
                                )}
                            </div>
                        </div>
                        {stock && (
                            <div className="space-y-2 text-[13px]">
                                <p>Symbol: <strong>{stock.symbol}</strong></p>
                                <p>Original currency: <strong>{stockCurrency}</strong></p>
                                <p>Live price: <strong className="font-mono">{formatCurrency(stockPrice)}</strong></p>
                                <p>Display currency: <strong>{displayCurrency}</strong></p>
                                {convertedPrice != null && stockCurrency !== displayCurrency && (
                                    <p>Converted price: <strong className="font-mono">{formatCurrency(convertedPrice)}</strong> <span className="text-[var(--mute)]">(via cached FX rates)</span></p>
                                )}
                                {rates?.stale && <p className="text-[12px] text-[var(--bad)]">FX rates are stale.</p>}
                            </div>
                        )}
                    </div>
                </Card>
            )}
        </div>
    );
}