/**
 * PriceSeriesChart — clean, professional price visualization.
 *
 * A restrained area/line chart with light grid lines, readable axis
 * labels, theme-aware colors and a hover crosshair with a price tag.
 */
import { useEffect, useMemo, useRef, useState } from 'react';
import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { selectPriceHistory, fetchPriceHistory } from '../../features/markets/marketSlice';
const LEFT_PAD = 50;
const RIGHT_PAD = 10;
const TOP_PAD = 12;
const BOTTOM_PAD = 24;
const MAX_RENDER_POINTS = 720;
function formatPrice(v) {
    return `$${v.toLocaleString(undefined, { minimumFractionDigits: 2, maximumFractionDigits: 2 })}`;
}
/** Keep a 48-hour series readable without rendering every minute. */
function downsample(points, maxPoints) {
    if (points.length <= maxPoints) return points;
    const step = (points.length - 1) / (maxPoints - 1);
    const result = [];
    for (let i = 0; i < maxPoints; i++) result.push(points[Math.round(i * step)]);
    return result;
}
function formatAxisTime(ms) {
    return new Date(ms).toLocaleString([], {
        month: 'short', day: 'numeric', hour: '2-digit', minute: '2-digit',
    });
}
/**
 * Draws real data only. By default the series is the backend quote history
 * for `symbol` (loaded from REST and extended by WebSocket ticks); pass
 * `series` ([{ time: epochMs, price }]) to chart something else, such as
 * executed trade prices. With fewer than two points it shows a waiting
 * message instead of inventing history.
 */
export function PriceSeriesChart({ symbol, currentPrice, height = 260, series }) {
    const dispatch = useAppDispatch();
    const containerRef = useRef(null);
    const [width, setWidth] = useState(0);
    const [hoverIndex, setHoverIndex] = useState(null);
    const usingQuoteHistory = series === undefined;
    useEffect(() => {
        if (symbol && usingQuoteHistory) dispatch(fetchPriceHistory(symbol));
    }, [dispatch, symbol, usingQuoteHistory]);
    useEffect(() => {
        const el = containerRef.current;
        if (!el)
            return;
        const observer = new ResizeObserver((entries) => {
            const w = entries[0]?.contentRect.width ?? 0;
            setWidth(Math.floor(w));
        });
        observer.observe(el);
        setWidth(el.clientWidth);
        return () => observer.disconnect();
    }, []);
    const ticks = useAppSelector(selectPriceHistory(symbol));
    const points = useMemo(() => {
        const baseSeries = series ?? ticks;
        // A single observation is real data: render it as a flat line at the
        // current price instead of leaving the chart empty while waiting.
        const source = baseSeries.length === 1 ? [baseSeries[0], baseSeries[0]] : baseSeries;
        return downsample(source, MAX_RENDER_POINTS).map((p) => ({
            time: formatAxisTime(p.time),
            open: p.price,
            high: p.price,
            low: p.price,
            close: p.price,
        }));
    }, [series, ticks]);
    const { minPrice, maxPrice } = useMemo(() => {
        const lows = points.map((p) => p.low);
        const highs = points.map((p) => p.high);
        const min = Math.min(...lows);
        const max = Math.max(...highs);
        const pad = (max - min) * 0.12 || 1;
        return { minPrice: min - pad, maxPrice: max + pad };
    }, [points]);
    const plotWidth = Math.max(0, width - LEFT_PAD - RIGHT_PAD);
    const plotHeight = height - TOP_PAD - BOTTOM_PAD;
    const lastClose = points[points.length - 1]?.close ?? currentPrice;
    const firstClose = points[0]?.close ?? lastClose;
    const rising = lastClose >= firstClose;
    const lineColor = rising ? 'var(--ok)' : 'var(--bad)';
    const xFor = (i) => LEFT_PAD + (points.length <= 1 ? 0 : (i / (points.length - 1)) * plotWidth);
    const yFor = (v) => TOP_PAD + plotHeight - ((v - minPrice) / (maxPrice - minPrice)) * plotHeight;
    const gridTicks = 4;
    const gridValues = Array.from({ length: gridTicks }, (_, i) => minPrice + ((maxPrice - minPrice) * i) / (gridTicks - 1));
    const activeIndex = hoverIndex ?? points.length - 1;
    const activePoint = points[activeIndex];
    const pointPath = points.map((p, i) => `${xFor(i).toFixed(2)},${yFor(p.close).toFixed(2)}`).join(' ');
    const areaPath = `M ${pointPath} L ${xFor(points.length - 1).toFixed(2)},${(TOP_PAD + plotHeight).toFixed(2)} L ${LEFT_PAD},${(TOP_PAD + plotHeight).toFixed(2)} Z`;
    function handleMouseMove(e) {
        if (points.length === 0)
            return;
        const rect = e.currentTarget.getBoundingClientRect();
        const offsetX = e.clientX - rect.left;
        const ratio = (offsetX - LEFT_PAD) / plotWidth;
        const index = Math.max(0, Math.min(points.length - 1, Math.round(ratio * (points.length - 1))));
        setHoverIndex(index);
    }
    const hasData = points.length >= 2;
    return (<div ref={containerRef} className="relative w-full select-none" style={{ height }} onMouseLeave={() => setHoverIndex(null)}>
      {!hasData && (<p className="flex h-full items-center justify-center text-[13px] text-[var(--mute)]">
          Waiting for price data…
        </p>)}
      {hasData && width > 0 && (<svg width={width} height={height} className="block" onMouseMove={handleMouseMove}>
          <defs>
            <linearGradient id={`area-${symbol}`} x1="0" y1="0" x2="0" y2="1">
              <stop offset="0%" stopColor={lineColor} stopOpacity="0.25"/>
              <stop offset="100%" stopColor={lineColor} stopOpacity="0"/>
            </linearGradient>
          </defs>

          {gridValues.map((v, gi) => {
                const y = yFor(v);
                return (<g key={gi}>
                <line x1={LEFT_PAD} y1={y} x2={LEFT_PAD + plotWidth} y2={y} stroke="var(--chart-grid)" strokeWidth={1}/>
                <text x={LEFT_PAD - 8} y={y + 3.5} textAnchor="end" className="font-mono tabular-nums" style={{ fill: 'var(--chart-label)', fontSize: 10 }}>
                  {formatPrice(v)}
                </text>
              </g>);
            })}

          {[...new Set([0, Math.floor((points.length - 1) / 2), points.length - 1])].map((i) => (<g key={i}>
              <line x1={xFor(i)} y1={TOP_PAD} x2={xFor(i)} y2={TOP_PAD + plotHeight} stroke="var(--chart-grid)" strokeWidth={1}/>
              <text x={xFor(i)} y={height - 7} textAnchor={i === 0 ? 'start' : i === points.length - 1 ? 'end' : 'middle'} style={{ fill: 'var(--chart-label)', fontSize: 10 }}>
                {points[i].time}
              </text>
            </g>))}

          <path d={areaPath} fill={`url(#area-${symbol})`}/>
          <polyline points={pointPath} fill="none" stroke={lineColor} strokeWidth={2.5} strokeLinecap="round" strokeLinejoin="round"/>

          {activePoint && (<g>
              <line x1={xFor(activeIndex)} y1={TOP_PAD} x2={xFor(activeIndex)} y2={TOP_PAD + plotHeight} stroke="var(--chart-grid)" strokeWidth={1} strokeDasharray="3 3"/>
              <circle cx={xFor(activeIndex)} cy={yFor(activePoint.close)} r={4} fill="var(--card)" stroke={lineColor} strokeWidth={2}/>
              <line x1={LEFT_PAD} y1={yFor(activePoint.close)} x2={LEFT_PAD + plotWidth} y2={yFor(activePoint.close)} stroke="var(--chart-grid)" strokeWidth={1} strokeDasharray="3 3"/>
            </g>)}
        </svg>)}

      {hasData && activePoint && width > 0 && (<div className="pointer-events-none absolute top-4 left-1/2 -translate-x-1/2 flex items-center gap-3 rounded-2xl border border-[var(--line)] bg-[var(--card)] px-4 py-2 shadow-[var(--shadow)]">
          <span className="text-[12px] font-semibold text-[var(--ink-faint)] tracking-wider uppercase">{activePoint.time}</span>
          <span className="font-mono text-[14px] font-bold tabular-nums" style={{ color: lineColor }}>
            {formatPrice(activePoint.close)}
          </span>
        </div>)}
    </div>);
}
