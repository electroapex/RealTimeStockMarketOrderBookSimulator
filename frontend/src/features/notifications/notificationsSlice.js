/**
 * Notifications slice — manages application-wide notification state.
 *
 * Stores toast-style notifications that can be triggered by any feature.
 * Auto-dismiss is handled by the component layer.
 */
import { createSlice, createEntityAdapter } from '@reduxjs/toolkit';
const notificationAdapter = createEntityAdapter({
    selectId: (n) => n.id,
    sortComparer: (a, b) => b.timestamp - a.timestamp,
});
const notificationsSlice = createSlice({
    name: 'notifications',
    initialState: notificationAdapter.getInitialState(),
    reducers: {
        addNotification: notificationAdapter.addOne,
        removeNotification: notificationAdapter.removeOne,
        markAsRead: (state, action) => {
            const n = state.entities[action.payload];
            if (n)
                n.read = true;
        },
        markAllAsRead: (state) => {
            Object.values(state.entities).forEach((n) => {
                if (n)
                    n.read = true;
            });
        },
        clearAll: notificationAdapter.removeAll,
    },
});
export const { addNotification, removeNotification, markAsRead, markAllAsRead, clearAll } = notificationsSlice.actions;
export const notificationsReducer = notificationsSlice.reducer;
const notificationSelectors = notificationAdapter.getSelectors((state) => state.notifications);
/** All notifications. */
export const selectAllNotifications = notificationSelectors.selectAll;
/** Unread notification count. */
export const selectUnreadCount = (state) => notificationSelectors.selectAll(state).filter((n) => !n.read).length;
