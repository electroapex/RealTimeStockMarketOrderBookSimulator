import { useAppSelector } from '../../app/store/hooks';

/**
 * Bottom status bar. Shown only when something is wrong or the data is not
 * live: backend/database unreachable, WebSocket reconnecting, a stale live
 * feed, or simulated prices (which must never pass for exchange data).
 */
export function OfflineStatusBar() {
    const { backendOnline, database, status } = useAppSelector((s) => s.marketDataMode);
    const socketStatus = useAppSelector((s) => s.realtime.status);

    let message = null;
    if (backendOnline === false) message = 'BACKEND OFFLINE · showing the last data received';
    else if (database === 'unavailable') message = 'DATABASE UNAVAILABLE · orders cannot be placed right now';
    else if (socketStatus === 'disconnected') message = 'REAL-TIME FEED DISCONNECTED · reconnecting…';
    else if (status?.mode === 'live' && status.stale) message = 'LIVE FEED STALE · the market-data provider has not updated recently';
    else if (status?.mode === 'simulated') message = 'SIMULATED DATA · deterministic model, not real exchange prices';
    if (!message) return null;

    return (
        <div className="fixed bottom-0 left-0 right-0 z-40 border-t border-[var(--line)] bg-[var(--card)] px-4 py-1.5 text-center text-[11.5px] font-semibold tracking-wide text-[var(--mute)] lg:left-auto lg:right-4 lg:bottom-3 lg:w-auto lg:rounded-full lg:border">
            {message}
        </div>
    );
}
