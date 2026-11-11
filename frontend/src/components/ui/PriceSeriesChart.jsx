/**
 * PriceSeriesChart — TradingView Lightweight Charts integration.
 *
 * Renders a professional line chart using TradingView's open-source
 * Lightweight Charts library. Data comes from the backend quote history
 * (REST + WebSocket ticks) or from an optional `series` prop (e.g.
 * executed trade prices in Analytics).
 *
 * Chart colours are derived from the project's CSS custom properties
 * (--bg, --ink, --line, --mute, --ok) so they follow the light/dark
 * theme automatically. A MutationObserver watches for data-theme changes
 * on <html> and re-applies colours without recreating the chart.
 *
 * @param {string} symbol   Instrument symbol (fetches history when no series prop).
 * @param {number} [_currentPrice] Current price (fallback when no history yet — currently unused).
 * @param {number} [height=260]   Chart height in pixels.
 * @param {Array}   [series]      Pre-computed series [{ time, price }]; overrides fetch.
 */
import { useEffect, useRef } from 'react';
import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { selectPriceHistory, fetchPriceHistory } from '../../pages/markets/marketSlice';
import { selectTheme } from '../../pages/settings/preferencesSlice';
import { createChart, LineSeries } from 'lightweight-charts';

/** Read a CSS custom property from a container element (React ref). */
function getCssVar(name, container) {
    const el = container;
    if (!el) return undefined;
    return getComputedStyle(el).getPropertyValue(name).trim() || undefined;
}

/** Build Lightweight Charts options from the current theme variables. */
function chartOptions({ height, width, container }) {
    return {
        height,
        width,
        layout: {
            background: { type: 'solid', color: getCssVar('--bg', container) || '#ffffff' },
            textColor: getCssVar('--ink', container) || '#1e293b',
            fontSize: 12,
            fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif',
        },
        grid: {
            vertLines: { color: getCssVar('--line', container) || '#e2e8f0' },
            horzLines: { color: getCssVar('--line', container) || '#e2e8f0' },
        },
        crosshair: {
            mode: 1,
            vertLine: {
                color: getCssVar('--mute', container) || '#64748b',
                style: 2,
                width: 1,
                labelVisible: true,
                labelBackgroundColor: getCssVar('--mute', container) || '#64748b',
            },
            horzLine: {
                color: getCssVar('--mute', container) || '#64748b',
                style: 2,
                width: 1,
                labelVisible: true,
                labelBackgroundColor: getCssVar('--mute', container) || '#64748b',
            },
        },
        rightPriceScale: {
            visible: true,
            borderColor: getCssVar('--line', container) || '#e2e8f0',
            scaleMargins: { top: 0.15, bottom: 0.15 },
        },
        leftPriceScale: {
            visible: true,
            borderColor: getCssVar('--line', container) || '#e2e8f0',
            scaleMargins: { top: 0.15, bottom: 0.15 },
        },
        timeScale: {
            visible: true,
            borderColor: getCssVar('--line', container) || '#e2e8f0',
            timeVisible: true,
            secondsVisible: false,
            rightOffset: 4,
            barSpacing: 6,
            minBarSpacing: 2,
        },
        watermark: {
            visible: false,
        },
    };
}

export function PriceSeriesChart({ symbol, _currentPrice, height = 260, series }) {
    const dispatch = useAppDispatch();
    const containerRef = useRef(null);
    const chartRef = useRef(null);
    const lineSeriesRef = useRef(null);
    const ticks = useAppSelector(selectPriceHistory(symbol));
    const theme = useAppSelector(selectTheme);

    // Create / recreate chart when symbol or height changes.
    useEffect(() => {
        if (!symbol || !containerRef.current) return;

        // Lightweight Charts needs a definite container width at creation time.
        const w = containerRef.current.clientWidth || 300;
        const _opts = chartOptions({ height, width: w, container: containerRef.current });
        const chart = createChart(containerRef.current, { ..._opts, layout: { ..._opts.layout, attributionLogo: false } });
        chartRef.current = chart;

        const lineSeries = chart.addSeries(LineSeries, {
            color: getCssVar('--ok', containerRef.current) || '#0ea5e9',
            lineWidth: 2,
            priceFormat: { type: 'price', precision: 2 },
            lastValueVisible: true,
            priceLineVisible: true,
        });
        lineSeriesRef.current = lineSeries;

        // Resize handling
        const resizeObserver = new ResizeObserver((entries) => {
            const w = entries[0]?.contentRect.width ?? 0;
            if (w > 0) chart.applyOptions({ width: w });
        });
        resizeObserver.observe(containerRef.current);

        return () => {
            resizeObserver.disconnect();
            chart.remove();
            chartRef.current = null;
            lineSeriesRef.current = null;
        };
    }, [symbol, height]);

    // Re-apply colours when the theme changes (React-driven, no DOM observer).
    useEffect(() => {
        const chart = chartRef.current;
        const lineSeries = lineSeriesRef.current;
        if (!chart || !containerRef.current) return;
        const w = containerRef.current.clientWidth || 300;
        chart.applyOptions(chartOptions({ height, width: w, container: containerRef.current }));
        lineSeries?.applyOptions({
            color: getCssVar('--ok', containerRef.current) || '#0ea5e9',
        });
    }, [theme, height]);

    // Update chart when data changes (new WebSocket ticks or series prop).
    useEffect(() => {
        const lineSeries = lineSeriesRef.current;
        if (!lineSeries) return;

        const dataSource = series ?? ticks;
        if (!dataSource || dataSource.length === 0) {
            lineSeries.setData([]);
            return;
        }

        const chartData = dataSource.map((p) => {
            const timeMs = p.quoteTime ? (Date.parse(p.quoteTime) || p.time) : p.time;
            return {
                time: Math.floor(timeMs / 1000), // Lightweight Charts uses epoch seconds
                value: p.price,
            };
        }).filter((c) => Number.isFinite(c.time));
        // Lightweight Charts requires strictly ascending, unique times.
        const byTime = new Map();
        for (const c of chartData) byTime.set(c.time, c);
        const sorted = [...byTime.values()].sort((a, b) => a.time - b.time);

        lineSeries.setData(sorted);
    }, [series, ticks]);

    // Fetch history from backend when no series prop is provided.
    useEffect(() => {
        if (symbol && series === undefined) {
            dispatch(fetchPriceHistory(symbol));
        }
    }, [symbol, dispatch, series]);

    if (!symbol) return null;

    return (
        <div
            ref={containerRef}
            className="w-full select-none"
            style={{ width: '100%', height, minHeight: height }}
        />
    );
}
