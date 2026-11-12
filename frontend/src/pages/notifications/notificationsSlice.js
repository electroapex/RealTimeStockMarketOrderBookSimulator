import { createSlice, createAsyncThunk, createEntityAdapter } from '@reduxjs/toolkit';
import {
    getNotifications,
    markNotificationRead,
    markAllNotificationsRead,
    deleteNotification,
    clearAllNotifications,
} from '../../api/notifications/notifications.api';

const adapter = createEntityAdapter({
    selectId: (n) => n.id,
    sortComparer: (a, b) => (b.createdAtMs || 0) - (a.createdAtMs || 0),
});

export const fetchNotifications = createAsyncThunk('notifications/fetch', async (params = {}) => {
    const res = await getNotifications(params);
    const data = res?.data ?? res;
    return { notifications: data?.notifications ?? [], unreadCount: data?.unreadCount ?? 0 };
});

export const markNotificationReadThunk = createAsyncThunk('notifications/markRead', async (id) => {
    await markNotificationRead(id);
    return id;
});

export const markAllNotificationsReadThunk = createAsyncThunk('notifications/markAllRead', async () => {
    await markAllNotificationsRead();
});

export const deleteNotificationThunk = createAsyncThunk('notifications/delete', async (id) => {
    await deleteNotification(id);
    return id;
});

export const clearAllNotificationsThunk = createAsyncThunk('notifications/clearAll', async () => {
    await clearAllNotifications();
});

const notificationsSlice = createSlice({
    name: 'notifications',
    initialState: adapter.getInitialState({ unreadCount: 0, isLoading: false }),
    reducers: {
        notificationCreated: (state, action) => {
            const n = action.payload;
            // A re-sync can replay an event that is already in the store; only
            // count a genuinely new unread notification once.
            const isNew = !state.entities[n.id];
            adapter.upsertOne(state, n);
            if (isNew && !n.isRead) state.unreadCount = (state.unreadCount || 0) + 1;
        },
        addNotification: (state, action) => {
            const n = action.payload;
            adapter.addOne(state, {
                id: n.id,
                title: n.title,
                message: n.message,
                category: 'system',
                eventType: n.type || 'toast',
                relatedSymbol: '',
                relatedTradeId: '',
                isRead: n.read ?? false,
                read: n.read ?? false,
                timestamp: n.timestamp || Date.now(),
                createdAtMs: n.timestamp || Date.now(),
            });
            if (n.read !== true) state.unreadCount = (state.unreadCount || 0) + 1;
        },
        removeNotification: (state, action) => {
            adapter.removeOne(state, action.payload);
        },
        markAsRead: (state, action) => {
            const n = state.entities[action.payload];
            if (n && !n.read) { n.read = true; n.isRead = true; state.unreadCount = Math.max(0, (state.unreadCount || 0) - 1); }
        },
        markAllAsRead: (state) => {
            Object.values(state.entities).forEach((n) => { if (n) { n.read = true; n.isRead = true; } });
            state.unreadCount = 0;
        },
        clearAll: (state) => {
            adapter.removeAll(state);
            state.unreadCount = 0;
        },
    },
    extraReducers: (builder) => {
        builder
            .addCase(fetchNotifications.pending, (state) => { state.isLoading = true; })
            .addCase(fetchNotifications.fulfilled, (state, action) => {
                state.isLoading = false;
                adapter.setAll(state, action.payload.notifications.map((n) => ({
                    id: n.id,
                    title: n.title,
                    message: n.message,
                    category: n.category,
                    eventType: n.eventType,
                    relatedSymbol: n.relatedSymbol,
                    relatedTradeId: n.relatedTradeId,
                    isRead: n.isRead,
                    read: n.isRead,
                    timestamp: n.createdAtMs,
                    createdAtMs: n.createdAtMs,
                })));
                state.unreadCount = action.payload.unreadCount;
            })
            .addCase(markNotificationReadThunk.fulfilled, (state, action) => {
                const n = state.entities[action.payload];
                if (n && !n.read) { n.read = true; n.isRead = true; state.unreadCount = Math.max(0, (state.unreadCount || 0) - 1); }
            })
            .addCase(markAllNotificationsReadThunk.fulfilled, (state) => {
                Object.values(state.entities).forEach((n) => { if (n) { n.read = true; n.isRead = true; } });
                state.unreadCount = 0;
            })
            .addCase(deleteNotificationThunk.fulfilled, (state, action) => {
                const n = state.entities[action.payload];
                if (n && !n.read) state.unreadCount = Math.max(0, (state.unreadCount || 0) - 1);
                adapter.removeOne(state, action.payload);
            })
            .addCase(clearAllNotificationsThunk.fulfilled, (state) => {
                adapter.removeAll(state);
                state.unreadCount = 0;
            });
    },
});

export const { notificationCreated, addNotification, removeNotification, markAsRead, markAllAsRead, clearAll } = notificationsSlice.actions;
export const notificationsReducer = notificationsSlice.reducer;

const selectors = adapter.getSelectors((state) => state.notifications);
export const selectAllNotifications = selectors.selectAll;
export const selectUnreadCount = (state) => state.notifications.unreadCount ?? 0;

export default notificationsSlice.reducer;
