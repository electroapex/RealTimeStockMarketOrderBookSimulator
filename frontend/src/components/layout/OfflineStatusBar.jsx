import { useAppSelector } from '../../app/store/hooks';

/**
 * Bottom status bar. Shown only when something is wrong: backend/database
 * unreachable, WebSocket reconnecting, or no historical dataset available.
 */
export function OfflineStatusBar() {
    const { backendOnline, database, status } = useAppSelector((s) => s.marketDataMode);
    const socketStatus = useAppSelector((s) => s.realtime.status);

    let message = null;
    if (backendOnline === false) message = 'BACKEND OFFLINE · showing the last data received';
    else if (database === 'unavailable') message = 'DATABASE UNAVAILABLE · orders cannot be placed right now';
    else if (socketStatus === 'disconnected') message = 'REAL-TIME FEED DISCONNECTED · reconnecting…';
    else if (status?.mode === 'unavailable') message = 'NO HISTORICAL DATA · run market_data_ingestion to add datasets';
    if (!message) return null;

    return (
        <div className="fixed bottom-0 left-0 right-0 z-40 border-t border-[var(--line)] bg-[var(--card)] px-4 py-1.5 text-center text-[11.5px] font-semibold tracking-wide text-[var(--mute)] lg:left-auto lg:right-4 lg:bottom-3 lg:w-auto lg:rounded-full lg:border">
            {message}
        </div>
    );
}
