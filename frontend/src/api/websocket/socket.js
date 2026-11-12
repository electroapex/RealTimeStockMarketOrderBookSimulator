/**
 * WebSocket service — applies backend events to the Redux store.
 *
 * Contract with the server (see backend WebSocketManager):
 *  - every message is `{ type, eventId, timestamp, data }`;
 *  - `eventId` increases by one per event, so an id that is not greater than
 *    the last applied one is a duplicate and is dropped, and a jump larger
 *    than one means events were missed and triggers a REST re-sync;
 *  - a `hello` event is sent on connect and carries the current eventId.
 *
 * On every (re)connect the app reloads its snapshot over REST (via
 * `onConnected`) and then applies events, so there is a single source of
 * truth: the backend. Reconnects use exponential back-off.
 */
import { setOrderBook } from '../../pages/order-book/orderBookSlice';
import { applyPriceUpdate } from '../../pages/markets/marketSlice';
import { orderUpdated } from '../../pages/trading/trading/tradingSlice';
import { tradeExecuted } from '../../pages/trading/trading/tradesSlice';
import { notificationCreated } from '../../pages/notifications/notificationsSlice';
import { setPortfolioAccount } from '../../pages/portfolio/portfolioAccountSlice';
import { setReplayStatus } from '../../pages/replay/replaySlice';
import { alertTriggered } from '../../pages/alerts/alertsSlice';
import { alertIsReached } from '../../pages/alerts/utils/alertsUtils.js';
import { selectAlertsIndex } from '../../pages/alerts/utils/alertsSelectors.js';
import { setConnectionStatus, recordEvent } from '../../pages/realtime/realtimeSlice';
import { Queue } from '../../dsa/data-structures/queue/Queue.js';

const MIN_RETRY_MS = 1000;
const MAX_RETRY_MS = 15000;

/**
 * Open the WebSocket and keep it open until the returned function is called.
 *
 * @param {Function} dispatch Redux dispatch.
 * @param {Function} onConnected Called after each (re)connect to re-sync over REST.
 * @param {Function} [getState] Store.getState, used to read price alerts.
 * @returns {Function} Cleanup that closes the socket and stops reconnecting.
 */
export function connectWebSocket(dispatch, onConnected, getState) {
    const eventQueue = new Queue();
    let socket = null;
    let retryTimer = null;
    let retryDelay = MIN_RETRY_MS;
    let shouldReconnect = true;
    let lastEventId = 0;
    let syncing = false;

    /** Apply one already-ordered event to Redux. */
    function applyEvent(message) {
        const { type, data } = message;
        if (type === 'market.price_update') {
            dispatch(applyPriceUpdate({ ...data, receivedAt: Date.now() }));
            evaluateAlerts(data);
        } else if (type === 'order.update') {
            dispatch(orderUpdated(data));
        } else if (type === 'trade.executed') {
            dispatch(tradeExecuted(data));
        } else if (type === 'orderbook.update') {
            dispatch(setOrderBook(data));
        } else if (type === 'replay.status' || type.startsWith('replay.')) {
            dispatch(setReplayStatus(data));
        } else if (type === 'portfolio.update') {
            dispatch(setPortfolioAccount(data));
        } else if (type === 'notification.created') {
            dispatch(notificationCreated({
                id: data.id,
                title: data.title,
                message: data.message,
                category: data.category,
                eventType: data.eventType,
                relatedSymbol: data.relatedSymbol,
                relatedTradeId: data.relatedTradeId,
                isRead: data.isRead,
                read: data.isRead,
                timestamp: data.createdAtMs,
                createdAtMs: data.createdAtMs,
            }));
        }
    }

    /**
     * Validate ordering and apply the event. While a REST re-sync is in
     * flight, later events stay in the FIFO queue so they are applied after
     * the snapshot instead of racing it.
     */
    function processEvent(message) {
        if (message.type === 'hello') {
            // A restarted server restarts its counter, so the baseline is reset here.
            lastEventId = message.eventId;
            retryDelay = MIN_RETRY_MS;
            dispatch(setConnectionStatus('connected'));
            startSync();
            return;
        }
        if (message.eventId <= lastEventId) return; // duplicate
        const missedEvents = lastEventId > 0 && message.eventId > lastEventId + 1;
        lastEventId = message.eventId;
        dispatch(recordEvent(message));
        if (missedEvents) {
            startSync();
            return;
        }
        applyEvent(message);
    }

    /** Reload the REST snapshot, then drain events that arrived meanwhile. */
    function startSync() {
        syncing = true;
        Promise.resolve()
            .then(onConnected)
            .catch(() => {})
            .finally(() => {
                syncing = false;
                drainQueue();
            });
    }

    function drainQueue() {
        if (syncing) return;
        while (!eventQueue.isEmpty()) {
            processEvent(eventQueue.dequeue());
            if (syncing) return;
        }
    }

    function enqueueMessage(message) {
        eventQueue.enqueue(message);
        drainQueue();
    }

    /** Fire any armed price alert that this quote reaches. */
    function evaluateAlerts(quote) {
        if (!getState) return;
        const price = Number(quote.price);
        if (!Number.isFinite(price)) return;
        const alerts = selectAlertsIndex(getState()).get(quote.symbol) || [];
        for (const alert of alerts) {
            if (alert.triggeredAt || !alertIsReached(alert, price)) continue;
            dispatch(alertTriggered({ id: alert.id, at: Date.now(), price }));
        }
    }

    function connect() {
        dispatch(setConnectionStatus('connecting'));
        eventQueue.clear();
        syncing = false;
        const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
        socket = new WebSocket(`${protocol}//${window.location.host}/ws`);

        socket.onmessage = (event) => {
            try {
                enqueueMessage(JSON.parse(event.data));
            } catch (error) {
                console.error('WebSocket message error:', error);
            }
        };

        socket.onclose = () => {
            eventQueue.clear();
            dispatch(setConnectionStatus('disconnected'));
            if (!shouldReconnect) return;
            retryTimer = setTimeout(connect, retryDelay);
            retryDelay = Math.min(retryDelay * 2, MAX_RETRY_MS);
        };

        socket.onerror = () => {
            // A failed handshake already leads to onclose, which schedules the
            // retry. Calling close() while CONNECTING only logs the browser's
            // "closed before the connection is established" warning.
            if (socket.readyState === WebSocket.OPEN) socket.close();
        };
    }

    connect();

    // Close the socket with a proper close frame when the page goes away.
    // Without this the dev proxy can log EPIPE while writing to a socket whose
    // browser tab no longer exists.
    const closeQuietly = (target, reason) => {
        if (!target) return;
        if (target.readyState === 0) {
            // Closing a socket that is still CONNECTING makes the browser log
            // "closed before the connection is established". Let the handshake
            // finish, then close it; nobody is listening for its events.
            target.onopen = () => {
                try { target.close(1000, reason); } catch { /* ignore */ }
            };
            return;
        }
        try { target.close(1000, reason); } catch { /* ignore */ }
    };

    const closeOnPageHide = () => {
        shouldReconnect = false;
        if (retryTimer) clearTimeout(retryTimer);
        closeQuietly(socket, 'page unload');
    };
    window.addEventListener('pagehide', closeOnPageHide);
    window.addEventListener('beforeunload', closeOnPageHide);

    return () => {
        window.removeEventListener('pagehide', closeOnPageHide);
        window.removeEventListener('beforeunload', closeOnPageHide);
        shouldReconnect = false;
        if (retryTimer) clearTimeout(retryTimer);
        if (socket) {
            // Avoid "closed before established" console noise during fast
            // mount/unmount (React StrictMode) or when the backend is down.
            socket.onmessage = null;
            socket.onclose = null;
            socket.onerror = null;
            closeQuietly(socket, 'unmounted');
        }
    };
}
