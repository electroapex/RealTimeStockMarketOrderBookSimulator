/**
 * CandlestickChart — TradingView Lightweight Charts candlestick series.
 *
 * Renders OHLCV candles from the backend. In historical mode it requests
 * aggregated candles from /api/market/history/:symbol?timeframe=...; otherwise
 * it falls back to /api/trades/candles (executed trades). The chart is
 * created once per symbol and updated in place so zoom/scroll position and
 * the theme are preserved across data refreshes.
 */
import { useEffect, useRef, useState } from 'react';
import { useAppSelector } from '../../app/store/hooks';
import { createChart, CandlestickSeries, HistogramSeries } from 'lightweight-charts';
import { api } from '../../services/api/client';
import { formatCurrency } from '../../utils/format';

const TIMEFRAMES = [
    { label: '1m', value: '1m', seconds: 60 },
    { label: '5m', value: '5m', seconds: 300 },
    { label: '15m', value: '15m', seconds: 900 },
    { label: '30m', value: '30m', seconds: 1800 },
    { label: '1h', value: '1h', seconds: 3600 },
    { label: '4h', value: '4h', seconds: 14400 },
    { label: '1d', value: '1d', seconds: 86400 },
];

function getCssVar(name) {
    return getComputedStyle(document.documentElement).getPropertyValue(name).trim() || undefined;
}

function chartOptions({ height, width }) {
    return {
        height,
        width,
        layout: {
            background: { type: 'solid', color: getCssVar('--bg') || '#ffffff' },
            textColor: getCssVar('--ink') || '#1e293b',
            fontSize: 12,
        },
        grid: {
            vertLines: { color: getCssVar('--line') || '#e2e8f0' },
            horzLines: { color: getCssVar('--line') || '#e2e8f0' },
        },
        crosshair: { mode: 1 },
        rightPriceScale: {
            visible: true,
            borderColor: getCssVar('--line') || '#e2e8f0',
            scaleMargins: { top: 0.1, bottom: 0.25 },
        },
        timeScale: {
            visible: true,
            borderColor: getCssVar('--line') || '#e2e8f0',
            timeVisible: true,
            secondsVisible: false,
            rightOffset: 4,
            barSpacing: 8,
            minBarSpacing: 2,
        },
        watermark: { visible: false },
    };
}

export function CandlestickChart({ symbol, height = 320 }) {
    const marketStatus = useAppSelector((s) => s.marketDataMode.status);
    const isHistorical = marketStatus?.mode === 'historical';
    const containerRef = useRef(null);
    const chartRef = useRef(null);
    const candleSeriesRef = useRef(null);
    const volumeSeriesRef = useRef(null);
    const [timeframe, setTimeframe] = useState('1m');
    const [candles, setCandles] = useState([]);
    const [error, setError] = useState('');
    const [hover, setHover] = useState(null);

    // Create chart once per symbol/height.
    useEffect(() => {
        if (!symbol || !containerRef.current) return;
        const w = containerRef.current.clientWidth || 300;
        const _opts = chartOptions({ height, width: w });
        const chart = createChart(containerRef.current, { ..._opts, layout: { ..._opts.layout, attributionLogo: false } });
        chartRef.current = chart;

        const candleSeries = chart.addSeries(CandlestickSeries, {
            upColor: getCssVar('--ok') || '#26a69a',
            downColor: getCssVar('--bad') || '#ef5350',
            borderVisible: true,
            wickVisible: true,
            borderColor: getCssVar('--ink') || '#378658',
            wickColor: getCssVar('--mute') || '#737375',
            priceFormat: { type: 'price', precision: 2 },
        });
        candleSeriesRef.current = candleSeries;

        const volumeSeries = chart.addSeries(HistogramSeries, {
            color: getCssVar('--mute') || '#94a3b8',
            priceFormat: { type: 'volume' },
            priceScaleId: 'volume',
        });
        chart.priceScale('volume').applyOptions({
            scaleMargins: { top: 0.8, bottom: 0 },
        });
        volumeSeriesRef.current = volumeSeries;

        const resizeObserver = new ResizeObserver((entries) => {
            const w = entries[0]?.contentRect.width ?? 0;
            if (w > 0 && chartRef.current) chartRef.current.applyOptions({ width: w });
        });
        resizeObserver.observe(containerRef.current);

        const themeObserver = new MutationObserver(() => {
            if (!chartRef.current) return;
            chartRef.current.applyOptions(chartOptions({ height, width: containerRef.current.clientWidth || 300 }));
            candleSeriesRef.current?.applyOptions({
                upColor: getCssVar('--ok') || '#26a69a',
                downColor: getCssVar('--bad') || '#ef5350',
                borderColor: getCssVar('--ink') || '#378658',
                wickColor: getCssVar('--mute') || '#737375',
            });
            volumeSeriesRef.current?.applyOptions({
                color: getCssVar('--mute') || '#94a3b8',
            });
        });
        themeObserver.observe(document.documentElement, { attributes: true, attributeFilter: ['data-theme'] });

        chart.subscribeCrosshairMove((param) => {
            if (!param || !param.time || !candleSeriesRef.current) {
                setHover(null);
                return;
            }
            const seriesData = param.seriesData.get(candleSeriesRef.current);
            if (seriesData) setHover(seriesData);
        });

        return () => {
            resizeObserver.disconnect();
            themeObserver.disconnect();
            chart.remove();
            chartRef.current = null;
            candleSeriesRef.current = null;
            volumeSeriesRef.current = null;
        };
    }, [symbol, height]);

    // Fetch candles when symbol or timeframe changes.
    useEffect(() => {
        if (!symbol) return;
        let cancelled = false;
        async function load() {
            setError('');
            const tf = TIMEFRAMES.find((t) => t.value === timeframe) || TIMEFRAMES[0];
            if (isHistorical) {
                try {
                    const data = await api.getHistoricalCandles(symbol, timeframe, 0, 0, 500);
                    const list = Array.isArray(data?.candles) ? data.candles : [];
                    if (cancelled) return;
                    if (list.length > 0) {
                        setCandles(list);
                        return;
                    }
                } catch {
                    // Fall through to trade-based candles.
                }
            }
            try {
                const data = await api.getCandles(symbol, tf.seconds);
                const list = Array.isArray(data?.candles) ? data.candles : [];
                if (cancelled) return;
                setCandles(list);
            } catch (e) {
                if (!cancelled) { setCandles([]); setError(e.message || 'Failed to load candles'); }
            }
        }
        load();
        return () => { cancelled = true; };
    }, [symbol, timeframe, isHistorical]);

    // Push data into the chart.
    useEffect(() => {
        const candleSeries = candleSeriesRef.current;
        const volumeSeries = volumeSeriesRef.current;
        if (!candleSeries) return;
        if (!candles || candles.length === 0) {
            candleSeries.setData([]);
            volumeSeries?.setData([]);
            return;
        }
        const candleData = candles.map((c) => ({
            time: Math.floor(Number(c.timeMs ?? c.timestampMs) / 1000),
            open: Number(c.open),
            high: Number(c.high),
            low: Number(c.low),
            close: Number(c.close),
        })).filter((c) => Number.isFinite(c.time));
        // dedupe by time (keep last)
        const byTime = new Map();
        for (const c of candleData) byTime.set(c.time, c);
        const sorted = [...byTime.values()].sort((a, b) => a.time - b.time);
        candleSeries.setData(sorted);

        if (volumeSeries) {
            const volData = candles.map((c) => ({
                time: Math.floor(Number(c.timeMs ?? c.timestampMs) / 1000),
                value: Number(c.volume || 0),
                color: Number(c.close) >= Number(c.open) ? (getCssVar('--ok') || '#26a69a') : (getCssVar('--bad') || '#ef5350'),
            })).filter((v) => Number.isFinite(v.time));
            const byV = new Map();
            for (const v of volData) byV.set(v.time, v);
            volumeSeries.setData([...byV.values()].sort((a, b) => a.time - b.time));
        }

    }, [candles]);

    const active = hover || (candles.length ? candles[candles.length - 1] : null);
    const activeCandle = active && (active.open !== undefined ? active : null);

    return (
        <div>
            <div className="mb-3 flex flex-wrap gap-1">
                {TIMEFRAMES.map((tf) => (
                    <button
                        key={tf.value}
                        type="button"
                        onClick={() => setTimeframe(tf.value)}
                        className={`rounded-lg px-3 py-1 text-[12px] font-semibold transition-all ${timeframe === tf.value ? 'bg-[var(--gold)] text-[#1a1405]' : 'bg-[var(--bg2)] text-[var(--mute)] hover:text-[var(--ink)]'}`}
                    >
                        {tf.label}
                    </button>
                ))}
            </div>
            {error && <p className="mb-2 text-[12px] text-[var(--bad)]">{error}</p>}
            {activeCandle && (
                <p className="mb-2 font-mono text-[12px] text-[var(--mute)]">
                    O {formatCurrency(activeCandle.open)} · H {formatCurrency(activeCandle.high)} · L {formatCurrency(activeCandle.low)} · C {formatCurrency(activeCandle.close)} · Vol {Number(activeCandle.volume || 0).toLocaleString()}
                </p>
            )}
            {!activeCandle && hover && (
                <p className="mb-2 font-mono text-[12px] text-[var(--mute)]">
                    O {formatCurrency(hover.open)} · H {formatCurrency(hover.high)} · L {formatCurrency(hover.low)} · C {formatCurrency(hover.close)}
                </p>
            )}
            <div ref={containerRef} className="w-full select-none" style={{ width: '100%', height, minHeight: height }} />
        </div>
    );
}