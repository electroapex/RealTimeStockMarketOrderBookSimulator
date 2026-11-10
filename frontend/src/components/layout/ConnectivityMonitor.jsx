import { useEffect, useRef } from 'react';
import { useAppDispatch } from '../../app/store/hooks';
import { setBackendHealth, setMarketStatus } from '../../features/market-data/marketDataModeSlice';
import { loadInitialData } from '../../features/realtime/loadInitialData';
import { api } from '../../services/api/client';

/**
 * Polls /api/health and /api/market/status so the UI can show whether the
 * backend and database are reachable and whether market data is loading,
 * historical or unavailable. Price and order data itself arrives over WebSocket.
 */
export function ConnectivityMonitor() {
    const dispatch = useAppDispatch();
    const lastMode = useRef(null);
    useEffect(() => {
        let active = true;
        const check = async () => {
            try {
                const [health, status] = await Promise.all([api.getHealth(), api.getMarketStatus()]);
                if (!active) return;
                dispatch(setBackendHealth({ online: true, database: health.database }));
                dispatch(setMarketStatus(status));
                // The first snapshot may arrive while the backend is still
                // parsing datasets (mode "loading"), so it has no prices yet.
                // Reload it once the data actually becomes available.
                const mode = status?.mode ?? null;
                if (lastMode.current !== mode) {
                    const wasLoading = lastMode.current === null || lastMode.current === 'loading';
                    lastMode.current = mode;
                    if (wasLoading && mode === 'historical') dispatch(loadInitialData());
                }
            } catch {
                if (!active) return;
                dispatch(setBackendHealth({ online: false }));
            }
        };
        check();
        const interval = setInterval(check, 10000);
        const onOnline = () => check();
        const onOffline = () => dispatch(setBackendHealth({ online: false }));
        window.addEventListener('online', onOnline);
        window.addEventListener('offline', onOffline);
        return () => {
            active = false;
            clearInterval(interval);
            window.removeEventListener('online', onOnline);
            window.removeEventListener('offline', onOffline);
        };
    }, [dispatch]);
    return null;
}
