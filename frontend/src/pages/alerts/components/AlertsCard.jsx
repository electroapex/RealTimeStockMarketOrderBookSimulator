import { useState } from 'react';
import { useAppDispatch, useAppSelector } from '../../../app/store/hooks';
import { selectAllStocks } from '../../markets/marketSlice';
import { addAlert, removeAlert, rearmAlert } from '../alertsSlice';
import { selectAlerts } from '../utils/alertsSelectors.js';
import { Card } from '../../../components/ui/Card';
import { Button } from '../../../components/ui/Button';
import { Badge } from '../../../components/ui/Badge';
import { formatCurrency } from '../../../utils/format/formatCurrency';
import { formatDateTime } from '../../../utils/format/formatDateTime';

const field = 'h-10 rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] px-3 text-[13px] text-[var(--ink)] focus:border-[var(--gold)] focus:outline-none';

export function AlertsCard() {
    const dispatch = useAppDispatch();
    const stocks = useAppSelector(selectAllStocks);
    const alerts = useAppSelector(selectAlerts);
    const [symbol, setSymbol] = useState('AAPL');
    const [direction, setDirection] = useState('above');
    const [target, setTarget] = useState('');
    const [error, setError] = useState('');

    function submit(e) {
        e.preventDefault();
        const value = Number(target);
        if (!(value > 0)) { setError('Enter a target price greater than zero.'); return; }
        setError('');
        dispatch(addAlert({ id: `alert_${Date.now()}_${Math.random().toString(36).slice(2, 6)}`, symbol, direction, target: value, createdAt: Date.now(), triggeredAt: null }));
        setTarget('');
    }

    return (<Card title="Price alerts" description="Checked against every live price update. Stored in this browser only (no accounts).">
      <form onSubmit={submit} className="mb-4 flex flex-wrap items-end gap-3">
        <label className="text-[12px] font-semibold text-[var(--ink-soft)]">Symbol
          <select aria-label="Alert symbol" value={symbol} onChange={(e) => setSymbol(e.target.value)} className={`${field} mt-1 block`}>
            {stocks.map((s) => <option key={s.symbol} value={s.symbol}>{s.symbol}</option>)}
          </select>
        </label>
        <label className="text-[12px] font-semibold text-[var(--ink-soft)]">Condition
          <select aria-label="Alert condition" value={direction} onChange={(e) => setDirection(e.target.value)} className={`${field} mt-1 block`}>
            <option value="above">Price rises to or above</option>
            <option value="below">Price falls to or below</option>
          </select>
        </label>
        <label className="text-[12px] font-semibold text-[var(--ink-soft)]">Target ($)
          <input aria-label="Alert target price" type="number" step="0.01" min="0" value={target} onChange={(e) => setTarget(e.target.value)} className={`${field} mt-1 block w-32 font-mono`}/>
        </label>
        <Button type="submit">Add alert</Button>
      </form>
      {error && <p role="alert" className="mb-3 text-[12px] text-[var(--bad)]">{error}</p>}
      {alerts.length === 0 ? (<p className="text-[13px] text-[var(--mute)]">No alerts yet.</p>) : (<ul className="divide-y divide-[var(--line)]">
        {alerts.map((a) => (<li key={a.id} className="flex flex-wrap items-center justify-between gap-3 py-2.5 text-[13px]">
            <span className="font-semibold text-[var(--ink)]">{a.symbol} <span className="font-normal text-[var(--mute)]">{a.direction === 'above' ? '≥' : '≤'}</span> <span className="font-mono">{formatCurrency(a.target)}</span></span>
            <span className="flex items-center gap-2">
              {a.triggeredAt ? (<><Badge variant="positive">Fired at {formatCurrency(a.triggeredPrice)}</Badge><span className="text-[11px] text-[var(--mute)]">{formatDateTime(new Date(a.triggeredAt).toISOString())}</span>
                <Button variant="ghost" size="sm" onClick={() => dispatch(rearmAlert(a.id))}>Re-arm</Button></>) : <Badge variant="info">Watching</Badge>}
              <Button variant="ghost" size="sm" onClick={() => dispatch(removeAlert(a.id))}>Delete</Button>
            </span>
          </li>))}
      </ul>)}
    </Card>);
}
