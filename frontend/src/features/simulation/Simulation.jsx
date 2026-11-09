/**
 * Simulation page — switch the opt-in liquidity bots on and off.
 *
 * The bots live in the backend (simulation/LiquidityBots). They place random
 * limit/market orders around the current market price, go through the same
 * matching engine and database as user orders, and every order is stored with
 * source = "bot" so it is never mistaken for a real order.
 */
import { useEffect, useState } from 'react';
import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { fetchSimulation, startSimulationThunk, stopSimulationThunk } from './simulationSlice';
import { PageHeader } from '../../components/ui/PageHeader';
import { Card } from '../../components/ui/Card';
import { Button } from '../../components/ui/Button';
import { Badge } from '../../components/ui/Badge';

export default function Simulation() {
    const dispatch = useAppDispatch();
    const sim = useAppSelector((s) => s.simulation);
    const [interval, setIntervalMs] = useState(800);

    useEffect(() => { dispatch(fetchSimulation()); }, [dispatch]);
    // Counters only change while the bots run, so poll gently then.
    useEffect(() => {
        if (!sim.running) return undefined;
        const timer = setInterval(() => dispatch(fetchSimulation()), 2000);
        return () => clearInterval(timer);
    }, [dispatch, sim.running]);

    return (<div className="space-y-6">
      <PageHeader title="Simulation" description="Opt-in liquidity bots that generate order flow so the book, trades and charts have activity."/>
      <Card title="Liquidity bots" action={<Badge variant={sim.running ? 'positive' : 'neutral'}>{sim.running ? 'RUNNING' : 'OFF'}</Badge>}>
        <p className="mb-4 max-w-2xl text-[13px] text-[var(--mute)]">
          When on, one bot order is placed every interval: a random instrument and side, usually a limit order within ±0.6% of the market price
          (about 1 in 10 is IOC, 1 in 7 is a market order). Orders are real simulator orders — matched, stored in MySQL and shown with a BOT badge.
          The bots are off by default and stop when you press Stop or the backend exits.
        </p>
        <div className="mb-5 flex flex-wrap items-end gap-3">
          <label className="text-[12px] font-semibold text-[var(--ink-soft)]">Order interval (ms)
            <input aria-label="Order interval" type="number" min="200" max="10000" step="100" value={interval} disabled={sim.running}
              onChange={(e) => setIntervalMs(Number(e.target.value))}
              className="mt-1 block h-10 w-36 rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] px-3 font-mono text-[13px] text-[var(--ink)]"/>
          </label>
          {sim.running
            ? <Button variant="danger" onClick={() => dispatch(stopSimulationThunk())}>Stop bots</Button>
            : <Button onClick={() => dispatch(startSimulationThunk(interval))}>Start bots</Button>}
        </div>
        {sim.error && <p role="alert" className="mb-3 text-[12px] text-[var(--bad)]">{sim.error}</p>}
        <dl className="grid max-w-md grid-cols-3 gap-4 text-center">
          <div><dt className="text-[11px] font-bold uppercase text-[var(--ink-faint)]">Interval</dt><dd className="font-mono text-[18px] font-bold text-[var(--ink)]">{sim.intervalMs} ms</dd></div>
          <div><dt className="text-[11px] font-bold uppercase text-[var(--ink-faint)]">Orders placed</dt><dd className="font-mono text-[18px] font-bold text-[var(--ink)]">{sim.ordersPlaced}</dd></div>
          <div><dt className="text-[11px] font-bold uppercase text-[var(--ink-faint)]">Failed</dt><dd className="font-mono text-[18px] font-bold text-[var(--ink)]">{sim.ordersFailed}</dd></div>
        </dl>
      </Card>
    </div>);
}
