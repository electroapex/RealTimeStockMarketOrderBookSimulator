/**
 * Candlestick chart (OHLC + volume bars) drawn as plain SVG.
 *
 * Candles come from GET /api/trades/candles, which aggregates executed trades
 * from the database. The chart reloads when a new trade for the symbol arrives.
 */
import { useEffect, useState } from 'react';
import { useAppSelector } from '../../app/store/hooks';
import { api } from '../../services/api/client';
import { formatCurrency } from '../../utils/format';

const INTERVALS = [
    { label: '15s', seconds: 15 },
    { label: '1m', seconds: 60 },
    { label: '5m', seconds: 300 },
    { label: '1h', seconds: 3600 },
];

export function CandleChart({ symbol, height = 280 }) {
    const [intervalSeconds, setIntervalSeconds] = useState(60);
    const [candles, setCandles] = useState([]);
    const [error, setError] = useState('');
    const [hover, setHover] = useState(null);
    // Re-fetch whenever the trade count changes (a new execution arrived).
    const tradeCount = useAppSelector((s) => s.trades.ids.length);

    useEffect(() => {
        let cancelled = false;
        api.getCandles(symbol, intervalSeconds)
            .then((data) => { if (!cancelled) { setCandles((data.candles || []).slice(-60)); setError(''); } })
            .catch((e) => { if (!cancelled) setError(e.message); });
        return () => { cancelled = true; };
    }, [symbol, intervalSeconds, tradeCount]);

    const width = 760;
    const volumeH = 48;
    const padL = 8, padR = 62, padT = 10, padB = 20;
    const plotH = height - volumeH - padT - padB;
    const plotW = width - padL - padR;

    let body;
    if (error) {
        body = <p className="py-10 text-center text-[13px] text-[var(--bad)]">{error}</p>;
    } else if (candles.length === 0) {
        body = <p className="py-10 text-center text-[13px] text-[var(--mute)]">No trades for {symbol} yet. Candles appear after the first execution (place a market order or start the optional bots).</p>;
    } else {
        const hi = Math.max(...candles.map((c) => c.high));
        const lo = Math.min(...candles.map((c) => c.low));
        const span = hi - lo || hi * 0.01 || 1;
        const maxVol = Math.max(...candles.map((c) => c.volume), 1);
        const slot = plotW / candles.length;
        const bodyW = Math.max(2, Math.min(18, slot * 0.6));
        const y = (price) => padT + (1 - (price - lo) / span) * plotH;
        const ticks = [0, 0.25, 0.5, 0.75, 1].map((f) => lo + span * f);
        const active = hover != null ? candles[hover] : candles[candles.length - 1];
        body = (<>
          <p className="mb-2 font-mono text-[12px] text-[var(--mute)]">
            O {formatCurrency(active.open)} · H {formatCurrency(active.high)} · L {formatCurrency(active.low)} · C {formatCurrency(active.close)} · Vol {active.volume.toLocaleString()}
          </p>
          <svg viewBox={`0 0 ${width} ${height}`} className="w-full" role="img" aria-label={`Candlestick chart for ${symbol}`}>
            {ticks.map((t) => (<g key={t}>
                <line x1={padL} x2={padL + plotW} y1={y(t)} y2={y(t)} stroke="var(--line)" strokeDasharray="3 4"/>
                <text x={padL + plotW + 6} y={y(t) + 4} fontSize="10" fill="var(--mute)" fontFamily="monospace">{t.toFixed(2)}</text>
              </g>))}
            {candles.map((c, i) => {
                const up = c.close >= c.open;
                const color = up ? 'var(--ok)' : 'var(--bad)';
                const cx = padL + slot * i + slot / 2;
                const top = y(Math.max(c.open, c.close));
                const h = Math.max(1.5, Math.abs(y(c.open) - y(c.close)));
                const vh = (c.volume / maxVol) * (volumeH - 6);
                return (<g key={c.timeMs} onMouseEnter={() => setHover(i)} onMouseLeave={() => setHover(null)}>
                    <rect x={cx - slot / 2} y={0} width={slot} height={height} fill="transparent"/>
                    <line x1={cx} x2={cx} y1={y(c.high)} y2={y(c.low)} stroke={color} strokeWidth="1.4"/>
                    <rect x={cx - bodyW / 2} y={top} width={bodyW} height={h} fill={color} rx="1"/>
                    <rect x={cx - bodyW / 2} y={padT + plotH + padB + (volumeH - 6 - vh)} width={bodyW} height={vh} fill={color} opacity="0.45"/>
                  </g>);
            })}
          </svg>
        </>);
    }

    return (<div>
      <div className="mb-3 flex gap-1">
        {INTERVALS.map((i) => (<button key={i.seconds} type="button" onClick={() => setIntervalSeconds(i.seconds)}
            className={`rounded-lg px-3 py-1 text-[12px] font-semibold transition-all ${intervalSeconds === i.seconds ? 'bg-[var(--gold)] text-[#1a1405]' : 'bg-[var(--bg2)] text-[var(--mute)] hover:text-[var(--ink)]'}`}>
            {i.label}
          </button>))}
      </div>
      {body}
    </div>);
}
