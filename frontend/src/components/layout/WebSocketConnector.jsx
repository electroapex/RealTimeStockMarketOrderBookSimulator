import { useEffect } from 'react';
import { useStore } from 'react-redux';
import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { connectWebSocket } from '../../services/websocket/socket';
import { loadInitialData } from '../../features/realtime/loadInitialData';

const RETRY_MS = 4000;

/**
 * Starts the real-time connection and guarantees the first data load.
 *
 * The REST snapshot is loaded on mount (it does not wait for the WebSocket),
 * retried every few seconds until it succeeds, and reloaded each time the
 * WebSocket (re)connects so a client that missed events is brought back in
 * line. Pages therefore never wait on the WebSocket to leave their spinner.
 */
export function WebSocketConnector() {
    const dispatch = useAppDispatch();
    const store = useStore();
    const initialLoad = useAppSelector((s) => s.realtime.initialLoad);

    useEffect(() => {
        return connectWebSocket(dispatch, () => dispatch(loadInitialData()), store.getState);
    }, [dispatch, store]);

    useEffect(() => {
        if (initialLoad === 'done') return undefined;
        dispatch(loadInitialData());
        const timer = setInterval(() => dispatch(loadInitialData()), RETRY_MS);
        return () => clearInterval(timer);
    }, [dispatch, initialLoad]);

    return null;
}
