/**
 * OrderBookDepth — clean asks / spread / bids depth visualization.
 *
 * Renders price, quantity and cumulative total per level with a subtle
 * depth bar. Levels are clickable to pre-fill an order at that price.
 */
import { useState } from 'react';
import { formatCurrency } from '../../utils/format/formatCurrency';
function withCumulativeTotals(levels) {
    let running = 0;
    let runningValue = 0;
    return levels.map((l) => {
        running += l.quantity;
        runningValue += l.price * l.quantity;
        return { ...l, total: running, totalValue: runningValue };
    });
}
function DepthRow({ level, maxTotal, side, onSelectPrice, }) {
    const depthPct = maxTotal > 0 ? (level.total / maxTotal) * 100 : 0;
    const isBuy = side === 'buy';
    const value = level.price * level.quantity;
    return (<button type="button" onClick={() => onSelectPrice?.(level.price, side)} className={`group relative grid w-full grid-cols-3 items-center px-4 sm:px-6 py-2.5 sm:py-[10px] text-[13px] transition-all duration-200 focus:outline-none focus:ring-1 focus:ring-[var(--gold)]/30 ${isBuy ? 'hover:bg-[color-mix(in_srgb,var(--ok)_8%,transparent)]' : 'hover:bg-[color-mix(in_srgb,var(--bad)_8%,transparent)]'}`}>
      <span className="pointer-events-none absolute inset-y-0" style={{
            width: `${depthPct}%`,
            right: isBuy ? undefined : 0,
            left: isBuy ? 0 : undefined,
            background: isBuy
                ? 'linear-gradient(90deg, color-mix(in srgb, var(--ok) 12%, transparent), transparent)'
                : 'linear-gradient(270deg, color-mix(in srgb, var(--bad) 12%, transparent), transparent)',
        }}/>
      <span className={`relative text-left font-mono font-semibold tabular-nums text-[13px] sm:text-[14px] ${isBuy ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>
        {formatCurrency(level.price)}
      </span>
      <span className="relative text-right tabular-nums text-[var(--mute)] text-[12.5px] sm:text-[13px]">
        {formatCurrency(value)}
      </span>
      <span className="relative text-right tabular-nums text-[var(--ink-faint)] font-medium text-[12px] sm:text-[13px]">
        {formatCurrency(level.totalValue ?? level.total * level.price)}
      </span>
    </button>);
}
export function OrderBookDepth({ asks, bids, midPrice, limit, onSelectPrice, }) {
    const [mobileTab, setMobileTab] = useState('all');
    const pAsks = withCumulativeTotals(limit ? asks.slice(0, limit) : asks);
    const pBids = withCumulativeTotals(limit ? bids.slice(0, limit) : bids);
    const maxTotal = Math.max(pAsks.reduce((acc, l) => acc + l.quantity, 0), pBids.reduce((acc, l) => acc + l.quantity, 0), 1);
    const bestAsk = pAsks[0];
    const bestBid = pBids[0];
    const spread = bestAsk && bestBid ? Math.max(0, bestAsk.price - bestBid.price) : null;
    const spreadPct = spread != null && midPrice > 0 ? (spread / midPrice) * 100 : null;
    return (<div className="overflow-hidden rounded-2xl border border-[var(--line)] bg-[var(--card)] shadow-[var(--shadow)]">
      <div className="flex items-center justify-between border-b border-[var(--line)] bg-[var(--bg2)] px-3 sm:px-4 py-2 text-[12px] sm:hidden">
        <span className="font-medium text-[var(--mute)]">Depth view</span>
        <div className="flex rounded-lg bg-[var(--card2)] p-0.5">
          {['all', 'asks', 'bids'].map((t) => (<button key={t} type="button" onClick={() => setMobileTab(t)} className={`rounded-md px-2.5 py-1 text-[11px] font-medium capitalize transition-colors ${mobileTab === t
                ? 'bg-[var(--card)] text-[var(--ink)] shadow-sm'
                : 'text-[var(--mute)] hover:text-[var(--ink)]'}`}>
              {t}
            </button>))}
        </div>
      </div>

      <div className="grid grid-cols-3 gap-2 border-b border-[var(--line)] bg-[var(--bg2)] px-4 sm:px-6 py-3 text-[11px] sm:text-[12px] font-bold uppercase tracking-wider text-[var(--gold2)]">
        <span>Price ($)</span>
        <span className="text-right">Value</span>
        <span className="text-right">Cumulative</span>
      </div>

      {(mobileTab === 'all' || mobileTab === 'asks') && (<div aria-label="Asks">
          {/* levels are best-first; show the best ask next to the spread */}
          {[...pAsks].reverse().map((ask) => (<DepthRow key={ask.price} level={ask} maxTotal={maxTotal} side="sell" onSelectPrice={onSelectPrice}/>))}
        </div>)}

      <div className="flex flex-wrap items-center justify-between gap-1 border-y border-[var(--line)] bg-[var(--bg2)] px-4 sm:px-6 py-3">
        <span className="text-[12px] sm:text-[13px] font-semibold tracking-wide uppercase text-[var(--mute)]">
          Spread{' '}
          <span className="font-mono font-semibold tabular-nums text-[var(--ink)]">
            {spread != null ? formatCurrency(spread) : '—'}
          </span>
          {spreadPct != null && (<span className="ml-2 font-mono text-[11px] sm:text-[12px] text-[var(--ink-faint)]">
              ({spreadPct.toFixed(3)}%)
            </span>)}
        </span>
        <span className="font-mono text-[12px] sm:text-[13px] font-semibold uppercase tracking-wide text-[var(--mute)]">
          Mid{' '}
          <span className="font-semibold tabular-nums text-[var(--ink)]">
            {formatCurrency(midPrice)}
          </span>
        </span>
      </div>

      {(mobileTab === 'all' || mobileTab === 'bids') && (<div aria-label="Bids">
          {pBids.map((bid) => (<DepthRow key={bid.price} level={bid} maxTotal={maxTotal} side="buy" onSelectPrice={onSelectPrice}/>))}
        </div>)}
    </div>);
}
