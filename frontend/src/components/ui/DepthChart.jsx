/**
 * Cumulative depth chart: how much quantity is resting at or better than each
 * price. Bids accumulate from the best bid downwards, asks from the best ask
 * upwards, drawn as two step areas that meet at the spread.
 */
import { formatCurrency } from '../../utils/format/formatCurrency';

function cumulative(levels) {
    let total = 0;
    return levels.map((l) => { total += l.quantity; return { price: l.price, total }; });
}

export function DepthChart({ bids, asks, height = 220 }) {
    if (bids.length === 0 && asks.length === 0) {
        return <p className="py-10 text-center text-[13px] text-[var(--mute)]">No resting orders to draw.</p>;
    }
    const bidPts = cumulative([...bids].sort((a, b) => b.price - a.price));   // best (highest) first
    const askPts = cumulative([...asks].sort((a, b) => a.price - b.price));   // best (lowest) first
    const prices = [...bidPts, ...askPts].map((p) => p.price);
    const lo = Math.min(...prices), hi = Math.max(...prices);
    const maxTotal = Math.max(...bidPts.map((p) => p.total), ...askPts.map((p) => p.total), 1);
    const w = 760, padX = 10, padT = 10, padB = 22;
    const x = (price) => padX + (hi === lo ? 0.5 : (price - lo) / (hi - lo)) * (w - 2 * padX);
    const y = (total) => padT + (1 - total / maxTotal) * (height - padT - padB);
    const base = height - padB;

    // Step path: horizontal to the next price, then vertical to the new cumulative total.
    function area(points, color) {
        if (points.length === 0) return null;
        let d = `M ${x(points[0].price)} ${base}`;
        let prev = 0;
        for (const p of points) {
            d += ` L ${x(p.price)} ${y(prev)} L ${x(p.price)} ${y(p.total)}`;
            prev = p.total;
        }
        const last = points[points.length - 1];
        d += ` L ${x(last.price)} ${base} Z`;
        return <path d={d} fill={color} fillOpacity="0.25" stroke={color} strokeWidth="1.5"/>;
    }
    return (<svg viewBox={`0 0 ${w} ${height}`} className="w-full" role="img" aria-label="Cumulative market depth">
      <line x1={padX} x2={w - padX} y1={base} y2={base} stroke="var(--line)"/>
      {area(bidPts, 'var(--ok)')}
      {area(askPts, 'var(--bad)')}
      <text x={padX} y={height - 6} fontSize="10" fill="var(--mute)" fontFamily="monospace">{formatCurrency(lo)}</text>
      <text x={w - padX} y={height - 6} fontSize="10" fill="var(--mute)" fontFamily="monospace" textAnchor="end">{formatCurrency(hi)}</text>
      <text x={padX} y={padT + 8} fontSize="10" fill="var(--mute)" fontFamily="monospace">max {maxTotal.toLocaleString()} shares</text>
    </svg>);
}
