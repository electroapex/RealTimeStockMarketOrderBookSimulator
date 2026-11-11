/**
 * Replay control panel for the historical replay engine.
 *
 * All actions go through Redux thunks that call the backend; the virtual
 * clock and state machine are owned by C++. This component only renders
 * the latest ReplayStatus and dispatches user intents.
 */
import { useEffect } from 'react';
import { useAppDispatch, useAppSelector } from '../../../app/store/hooks';
import {
    fetchReplayStatus,
    startReplayThunk,
    pauseReplayThunk,
    resumeReplayThunk,
    stopReplayThunk,
    restartReplayThunk,
    setReplaySpeedThunk,
    seekReplayThunk,
    selectReplayStatus,
    selectReplayLoading,
} from '../replaySlice';
import { Card } from '../../../components/ui/Card';
import { Button } from '../../../components/ui/Button';

const SPEEDS = [1, 2, 5, 10, 30, 60];

export default function ReplayControls() {
    const dispatch = useAppDispatch();
    const status = useAppSelector(selectReplayStatus);
    const loading = useAppSelector(selectReplayLoading);

    useEffect(() => {
        dispatch(fetchReplayStatus());
    }, [dispatch]);

    if (!status) {
        return (
            <Card title="Historical replay" description="Replay controls">
                <p className="text-[13px] text-[var(--mute)]">Replay status unavailable (no dataset loaded or backend offline).</p>
            </Card>
        );
    }

    const state = status.state || 'stopped';
    const isPlaying = state === 'playing';
    const isPaused = state === 'paused';
    const isStopped = state === 'stopped' || state === 'completed';

    function fmtMs(ms) {
        if (!ms) return '—';
        return new Date(ms).toLocaleString();
    }

    return (
        <Card title="Historical replay" description={`State: ${state} · Speed: ${status.speed || 1}x`}>
            <div className="space-y-4">
                <div className="flex flex-wrap gap-2">
                    <Button size="sm" disabled={loading || isPlaying} onClick={() => dispatch(startReplayThunk())}>Play</Button>
                    <Button size="sm" disabled={loading || !isPlaying} onClick={() => dispatch(pauseReplayThunk())}>Pause</Button>
                    <Button size="sm" disabled={loading || !isPaused} onClick={() => dispatch(resumeReplayThunk())}>Resume</Button>
                    <Button size="sm" disabled={loading || isStopped} onClick={() => dispatch(stopReplayThunk())}>Stop</Button>
                    <Button size="sm" disabled={loading} onClick={() => dispatch(restartReplayThunk())}>Restart</Button>
                </div>

                <div className="flex flex-wrap items-center gap-2">
                    <span className="text-[12px] font-semibold text-[var(--mute)]">Speed</span>
                    {SPEEDS.map((s) => (
                        <button
                            key={s}
                            type="button"
                            disabled={loading}
                            onClick={() => dispatch(setReplaySpeedThunk(s))}
                            className={`rounded-lg px-2 py-1 text-[12px] font-semibold transition-all ${status.speed === s ? 'bg-[var(--gold)] text-[#1a1405]' : 'bg-[var(--bg2)] text-[var(--mute)] hover:text-[var(--ink)]'}`}
                        >
                            {s}x
                        </button>
                    ))}
                </div>

                <div className="grid gap-2 text-[12px] text-[var(--mute)] sm:grid-cols-2">
                    <p>Virtual time: <span className="font-mono text-[var(--ink)]">{fmtMs(status.virtualTimeMs)}</span></p>
                    <p>Position: <span className="font-mono text-[var(--ink)]">{fmtMs(status.positionMs)}</span></p>
                    <p>Start: <span className="font-mono text-[var(--ink)]">{fmtMs(status.startTimeMs)}</span></p>
                    <p>End: <span className="font-mono text-[var(--ink)]">{fmtMs(status.endTimeMs)}</span></p>
                    <p>Candles: <span className="font-mono text-[var(--ink)]">{status.totalCandles ?? 0}</span></p>
                    <p>Processed: <span className="font-mono text-[var(--ink)]">{status.stats?.candlesProcessed ?? 0}</span></p>
                </div>

                <div className="flex items-center gap-2">
                    <input
                        type="range"
                        min={status.startTimeMs || 0}
                        max={status.endTimeMs || 0}
                        value={status.positionMs || status.startTimeMs || 0}
                        onChange={(e) => dispatch(seekReplayThunk(Number(e.target.value)))}
                        className="w-full"
                    />
                </div>
            </div>
        </Card>
    );
}