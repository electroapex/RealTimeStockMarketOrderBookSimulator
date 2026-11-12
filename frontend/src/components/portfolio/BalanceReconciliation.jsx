/**
 * BalanceReconciliation — live bridge from net deposits to total equity.
 *
 * Explains where P&L sits instead of treating it as a second cash movement:
 * unrealized P&L is already inside the holdings market value, and realized
 * P&L is already inside cash through the sale proceeds. Total P&L is simply
 * equity minus net deposits, so nothing is counted twice.
 */
import { formatCurrency } from '../../utils/format/formatCurrency';

const toneFor = (value) =>
    value > 0 ? 'text-[var(--ok)]' : value < 0 ? 'text-[var(--bad)]' : 'text-[var(--ink)]';

export function BalanceReconciliation({
    account,
    cashBalance,
    holdingsValue = 0,
    unrealizedPnl,
    compact = false,
}) {
    const cash = Number(cashBalance ?? account?.cashBalance ?? 0);
    const holdings = Number(holdingsValue || 0);
    const equity = cash + holdings;
    const netDeposits = Number(account?.netDeposits ?? 0);
    const unrealized = Number(unrealizedPnl ?? account?.totalUnrealizedPnl ?? 0);
    const realized = Number(account?.realizedPnl ?? 0);
    const hasBaseline = netDeposits > 0;
    const totalPnl = hasBaseline ? equity - netDeposits : Number(account?.totalPnl ?? 0);
    const growth = hasBaseline ? (totalPnl / netDeposits) * 100 : 0;
    const cashPercent = equity > 0 ? Math.min(100, Math.max(0, (cash / equity) * 100)) : 0;

    const rows = [
        { label: 'Net deposits', value: netDeposits, strong: true },
        { label: 'Cash balance', value: cash, divider: true },
        { label: 'Holdings value (market)', value: holdings },
        { label: 'Total equity', value: equity, strong: true, divider: true },
        { label: 'Unrealized P&L', value: unrealized, tone: true },
        { label: 'Realized P&L', value: realized, tone: true },
        { label: 'Total P&L', value: totalPnl, strong: true, tone: true, divider: true },
    ];

    return (
        <div className={`grid gap-5 ${compact ? '' : 'lg:grid-cols-[1.05fr_1fr]'}`}>
            <div className="space-y-1">
                {rows.map((row) => (
                    <div key={row.label}>
                        {row.divider && <div className="my-2 border-t border-[var(--line)]" />}
                        <div className="flex items-center justify-between gap-3 text-[12.5px]">
                            <span className={row.strong ? 'font-semibold text-[var(--ink)]' : 'text-[var(--mute)]'}>
                                {row.label}
                            </span>
                            <span className={`font-mono tabular-nums ${row.strong ? 'font-bold' : 'font-medium'} ${row.tone ? toneFor(row.value) : 'text-[var(--ink)]'}`}>
                                {formatCurrency(row.value)}
                            </span>
                        </div>
                    </div>
                ))}
            </div>

            <div className="space-y-4">
                <div>
                    <div className="flex items-center justify-between text-[11px] font-semibold uppercase tracking-wide text-[var(--mute)]">
                        <span>Equity composition</span>
                        <span>{formatCurrency(equity)}</span>
                    </div>
                    <div className="mt-2 flex h-3 overflow-hidden rounded-full bg-[var(--bg2)]">
                        <div className="h-full bg-[var(--gold)]" style={{ width: `${cashPercent}%` }} title="Cash" />
                        <div className="h-full bg-[var(--acc)]" style={{ width: `${100 - cashPercent}%` }} title="Holdings" />
                    </div>
                    <div className="mt-1.5 flex items-center justify-between text-[11px] text-[var(--mute)]">
                        <span>Cash {formatCurrency(cash)}</span>
                        <span>Holdings {formatCurrency(holdings)}</span>
                    </div>
                </div>

                <div className="rounded-xl border border-[var(--line)] bg-[var(--bg2)] p-3">
                    <p className="text-[12px] font-semibold text-[var(--ink)]">How P&L merges into the balance</p>
                    <ul className="mt-1.5 space-y-1 text-[11.5px] leading-relaxed text-[var(--mute)]">
                        <li>• Unrealized P&amp;L is already inside the holdings market value.</li>
                        <li>• Realized P&amp;L is already inside cash (it arrived as sale proceeds).</li>
                        <li>• Total P&amp;L = total equity − net deposits, so nothing is counted twice.</li>
                    </ul>
                </div>

                <div className="flex items-center justify-between rounded-xl border border-[var(--line)] px-3 py-2 text-[12px]">
                    <span className="text-[var(--mute)]">Growth on deposits</span>
                    <span className={`font-mono font-semibold tabular-nums ${toneFor(totalPnl)}`}>
                        {hasBaseline ? `${growth >= 0 ? '+' : ''}${growth.toFixed(2)}%` : '—'}
                    </span>
                </div>
            </div>
        </div>
    );
}
