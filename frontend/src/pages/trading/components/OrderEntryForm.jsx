/**
 * Order Entry Form — buy/sell panel for market, limit, stop and stop-limit orders
 * with a time-in-force choice (GTC / IOC / FOK).
 *
 * The form only collects and validates input; the order is sent to the
 * backend by the parent. Estimates come from the real order book depth and
 * are clearly labelled as estimates. There is no account model in the
 * simulator, so no balance or holdings checks are made here.
 */
import { useState } from 'react';
import { Button } from '../../../components/ui/Button';
import { formatCurrency } from '../../../utils/format/formatCurrency';

const MAX_QUANTITY = 1000000;
const inputClass = 'h-10 w-full rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] px-3 font-mono text-[13px] text-[var(--ink)] focus:border-[var(--gold)] focus:outline-none';

/**
 * Walk the opposite side of the book to estimate what a market order would get.
 * @param {'buy'|'sell'} side
 * @param {number} quantity
 * @param {{asks: Array, bids: Array}} orderBook levels sorted best-first
 * @returns {{avg: number, filled: number, insufficient: boolean}}
 */
function estimateMarket(side, quantity, orderBook) {
    const levels = side === 'buy' ? orderBook?.asks ?? [] : orderBook?.bids ?? [];
    let remaining = quantity;
    let cost = 0;
    let filled = 0;
    for (const level of levels) {
        if (remaining <= 0) break;
        const take = Math.min(remaining, level.quantity || 0);
        cost += take * level.price;
        filled += take;
        remaining -= take;
    }
    return { avg: filled > 0 ? cost / filled : 0, filled, insufficient: remaining > 0 };
}

/**
 * @param {object} props
 * @param {string} props.symbol
 * @param {number|null} props.currentPrice last quote, used as the default limit price
 * @param {{asks: Array, bids: Array}} props.orderBook
 * @param {'buy'|'sell'} [props.initialSide]
 * @param {string} [props.initialPrice] pre-filled limit price
 * @param {boolean} [props.isSubmitting]
 * @param {(order: {symbol: string, side: string, type: string, price?: number, quantity: number}) => void} props.onSubmit
 */
export function OrderEntryForm({ symbol, currentPrice, orderBook, initialSide = 'buy', initialPrice, isSubmitting = false, onSubmit }) {
    const [side, setSide] = useState(initialSide);
    const [type, setType] = useState('limit');
    const [priceInput, setPriceInput] = useState(() => initialPrice ?? (currentPrice != null ? currentPrice.toFixed(2) : ''));
    const [quantityInput, setQuantityInput] = useState('1');
    const [triggerInput, setTriggerInput] = useState(() => (currentPrice != null ? currentPrice.toFixed(2) : ''));
    const [timeInForce, setTimeInForce] = useState('GTC');
    const [error, setError] = useState('');
    const [showPreview, setShowPreview] = useState(false);

    const numQty = Number(quantityInput);
    const numPrice = Number(priceInput);
    const isStop = type === 'stop' || type === 'stop_limit';
    const needsPrice = type === 'limit' || type === 'stop_limit';
    const numTrigger = Number(triggerInput);
    const marketEst = type === 'market' ? estimateMarket(side, numQty || 0, orderBook) : null;
    const unitPrice = type === 'market' ? marketEst.avg : numPrice;
    const estimatedTotal = unitPrice > 0 && numQty > 0 ? unitPrice * numQty : 0;

    const bestBid = orderBook?.bids?.length ? orderBook.bids[0].price : null;
    const bestAsk = orderBook?.asks?.length ? orderBook.asks[0].price : null;
    const spread = bestBid != null && bestAsk != null ? bestAsk - bestBid : null;

    function handleSubmit(e) {
        e.preventDefault();
        setError('');
        if (!Number.isInteger(numQty) || numQty < 1 || numQty > MAX_QUANTITY) {
            setError(`Quantity must be a whole number between 1 and ${MAX_QUANTITY.toLocaleString()}.`);
            return;
        }
        if (needsPrice && !(numPrice > 0)) {
            setError('Enter a limit price greater than zero.');
            return;
        }
        if (isStop && !(numTrigger > 0)) {
            setError('Enter a trigger price greater than zero.');
            return;
        }
        setShowPreview(true);
    }

    function confirmOrder() {
        setShowPreview(false);
        const order = { symbol, side, type, quantity: numQty };
        if (needsPrice) order.price = numPrice;
        if (isStop) order.triggerPrice = numTrigger;
        if (!isStop) order.timeInForce = timeInForce;
        onSubmit(order);
    }

    return (
        <form onSubmit={handleSubmit} className="self-start rounded-2xl border border-[var(--line)] bg-[var(--card)] p-5 shadow-[var(--shadow)] card-accent">
            <div className="mb-4">
                <h2 className="font-display text-[15px] font-bold text-[var(--ink)]">New order</h2>
                <p className="mt-0.5 text-[12px] text-[var(--mute)]">{symbol} · Order entry</p>
            </div>

            <div className="mb-4 grid grid-cols-2 gap-1 rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] p-1">
                {['buy', 'sell'].map((s) => (
                    <button key={s} type="button" onClick={() => setSide(s)}
                        className={`rounded-lg py-2 text-[13px] font-bold uppercase tracking-wide transition-all ${side === s
                            ? s === 'buy' ? 'bg-[var(--ok)] text-white shadow-sm' : 'bg-[var(--bad)] text-white shadow-sm'
                            : 'text-[var(--mute)] hover:text-[var(--ink)]'}`}>
                        {s}
                    </button>
                ))}
            </div>

            <div className="mb-4">
                <p className="mb-1.5 text-[12.5px] font-semibold text-[var(--ink-soft)]">Order type</p>
                <div className="grid grid-cols-2 gap-1 rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] p-1">
                    {['market', 'limit', 'stop', 'stop_limit'].map((t) => (
                        <button key={t} type="button" onClick={() => setType(t)}
                            className={`rounded-lg py-1.5 text-[12px] font-semibold capitalize transition-all ${type === t
                                ? 'bg-[var(--card)] text-[var(--ink)] shadow-sm'
                                : 'text-[var(--mute)] hover:text-[var(--ink)]'}`}>
                            {t.replace('_', '-')}
                        </button>
                    ))}
                </div>
            </div>

            <div className="mb-3 grid grid-cols-2 gap-2 text-[12px]">
                <button type="button" disabled={bestBid == null} onClick={() => setPriceInput(bestBid.toFixed(2))}
                    className="rounded-lg border border-[var(--line)] bg-[var(--bg2)] px-2 py-1 text-[var(--mute)] hover:border-[var(--gold)] disabled:opacity-60">
                    Bid {formatCurrency(bestBid)}
                </button>
                <button type="button" disabled={bestAsk == null} onClick={() => setPriceInput(bestAsk.toFixed(2))}
                    className="rounded-lg border border-[var(--line)] bg-[var(--bg2)] px-2 py-1 text-[var(--mute)] hover:border-[var(--gold)] disabled:opacity-60">
                    Ask {formatCurrency(bestAsk)}
                </button>
            </div>
            {spread !== null && <p className="mb-3 text-[11px] text-[var(--mute)]">Spread: {formatCurrency(spread)}</p>}
            {type === 'market' && numQty > 0 && (
                <p className="mb-3 text-[11px] text-[var(--mute)]">
                    {marketEst.filled > 0
                        ? `Estimated from current depth: ${formatCurrency(marketEst.avg)} avg for ${marketEst.filled}/${numQty}`
                        : 'No resting liquidity on the opposite side.'}
                    {marketEst.filled > 0 && marketEst.insufficient ? ' The rest would be cancelled.' : ''}
                </p>
            )}

            <div className="space-y-4">
                {isStop && (
                    <div>
                        <label htmlFor="order-trigger" className="mb-1.5 block text-[12.5px] font-semibold text-[var(--ink-soft)]">Trigger price ($)</label>
                        <input id="order-trigger" type="number" step="0.01" min="0" value={triggerInput}
                            onChange={(e) => setTriggerInput(e.target.value)} className={inputClass} />
                        <p className="mt-1 text-[11px] text-[var(--mute)]">
                            Waits off-book until the market price {side === 'buy' ? 'rises to or above' : 'falls to or below'} this level, then becomes a {type === 'stop' ? 'market' : 'limit'} order.
                        </p>
                    </div>
                )}
                {needsPrice && (
                    <div>
                        <label htmlFor="order-price" className="mb-1.5 block text-[12.5px] font-semibold text-[var(--ink-soft)]">Limit price ($)</label>
                        <input id="order-price" type="number" step="0.01" min="0" value={priceInput}
                            onChange={(e) => setPriceInput(e.target.value)} className={inputClass} />
                    </div>
                )}

                <div>
                    <label htmlFor="order-qty" className="mb-1.5 block text-[12.5px] font-semibold text-[var(--ink-soft)]">Quantity</label>
                    <input id="order-qty" type="number" step="1" min="1" value={quantityInput}
                        onChange={(e) => setQuantityInput(e.target.value)} className={inputClass} />
                </div>

                {!isStop && (
                    <div>
                        <label htmlFor="order-tif" className="mb-1.5 block text-[12.5px] font-semibold text-[var(--ink-soft)]">Time in force</label>
                        <select id="order-tif" value={timeInForce} onChange={(e) => setTimeInForce(e.target.value)} className={inputClass}>
                            <option value="GTC">GTC — good till cancelled</option>
                            <option value="IOC">IOC — immediate or cancel</option>
                            <option value="FOK">FOK — fill or kill</option>
                        </select>
                    </div>
                )}

                <div className="space-y-1.5 rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] px-3 py-3">
                    <div className="flex items-center justify-between text-[12.5px]">
                        <span className="text-[var(--mute)]">{type === 'market' ? 'Estimated value' : 'Order value'}</span>
                        <span className="font-mono font-bold tabular-nums text-[var(--ink)]">{estimatedTotal > 0 ? formatCurrency(estimatedTotal) : '—'}</span>
                    </div>
                </div>

                {error && <p role="alert" className="text-[12px] text-[var(--bad)]">{error}</p>}

                <Button type="submit" variant={side === 'buy' ? 'success' : 'danger'} size="lg" className="w-full" disabled={isSubmitting}>
                    {isSubmitting ? 'Submitting...' : `${side === 'buy' ? 'Buy' : 'Sell'} ${symbol}`}
                </Button>
            </div>

            {showPreview && (
                <div className="mt-4 rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] p-3 text-[12px]">
                    <p className="mb-2 font-semibold text-[var(--ink)]">Confirm order</p>
                    <p>{side.toUpperCase()} {numQty} {symbol} {isStop ? `· ${type === 'stop' ? 'stop' : 'stop-limit'} trigger ${formatCurrency(numTrigger)}` : ''} {needsPrice ? `@ ${formatCurrency(numPrice)} limit` : 'at market'}{!isStop ? ` · ${timeInForce}` : ''}</p>
                    <div className="mt-2 flex gap-2">
                        <Button type="button" variant="primary" size="sm" onClick={confirmOrder}>Confirm</Button>
                        <Button type="button" variant="secondary" size="sm" onClick={() => setShowPreview(false)}>Cancel</Button>
                    </div>
                </div>
            )}
        </form>
    );
}
