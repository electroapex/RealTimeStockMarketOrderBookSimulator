import { useEffect } from 'react';
import { useAppDispatch } from '../../app/store/hooks';
import { setBackendHealth, setMarketStatus } from '../../features/market-data/marketDataModeSlice';
import { api } from '../../services/api/client';

/**
 * Polls /api/health and /api/market/status so the UI can show whether the
 * backend and database are reachable and whether market data is live,
 * simulated or stale. Price and order data itself arrives over WebSocket.
 */
export function ConnectivityMonitor() {
    const dispatch = useAppDispatch();
    useEffect(() => {
        let active = true;
        const check = async () => {
            try {
                const [health, status] = await Promise.all([api.getHealth(), api.getMarketStatus()]);
                if (!active) return;
                dispatch(setBackendHealth({ online: true, database: health.database }));
                dispatch(setMarketStatus(status));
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
