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
import { setOrderBook } from '../../features/order-book/orderBookSlice';
import { applyPriceUpdate } from '../../features/markets/marketSlice';
import { orderUpdated } from '../../features/trading/tradingSlice';
import { tradeExecuted } from '../../features/trading/tradesSlice';
import { addNotification } from '../../features/notifications/notificationsSlice';
import { notificationCreated } from '../../features/notifications/notificationsSlice';
import { alertTriggered, alertIsReached, selectAlertsIndex } from '../../features/alerts/alertsSlice';
import { setConnectionStatus, recordEvent } from '../../features/realtime/realtimeSlice';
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
            dispatch(addNotification({
                id: `trade_${data.id}`,
                type: 'success',
                title: 'Trade executed',
                message: `${data.quantity} ${data.symbol} @ $${Number(data.price).toFixed(2)}`,
                timestamp: Date.parse(data.executedAt) || Date.now(),
                read: false,
            }));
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
            dispatch(addNotification({
                id: `alert_fire_${alert.id}_${Date.now()}`,
                type: 'warning',
                title: `Price alert: ${alert.symbol}`,
                message: `${alert.symbol} is $${price.toFixed(2)} (${alert.direction === 'above' ? 'at or above' : 'at or below'} $${alert.target.toFixed(2)})`,
                timestamp: Date.now(),
                read: false,
            }));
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
            // onclose follows and schedules the retry.
            socket.close();
        };
    }

    connect();

    // Close the socket with a proper close frame when the page goes away.
    // Without this the dev proxy can log EPIPE while writing to a socket whose
    // browser tab no longer exists.
    const closeOnPageHide = () => {
        shouldReconnect = false;
        if (retryTimer) clearTimeout(retryTimer);
        if (!socket) return;
        try { socket.close(1000, 'page unload'); } catch { /* ignore */ }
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
            socket.onopen = null;
            socket.onmessage = null;
            socket.onclose = null;
            socket.onerror = null;
            try { socket.close(); } catch { /* ignore */ }
        }
    };
}
