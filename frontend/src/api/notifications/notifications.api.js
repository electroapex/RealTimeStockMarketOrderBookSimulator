/**
 * Notifications API module.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch notifications.
 *
 * @param {object} [params] Query params (category, unread, limit, offset).
 * @returns {Promise<*>} Notifications payload.
 */
export async function getNotifications(params = {}) {
    const qs = new URLSearchParams();
    if (params.category) qs.set('category', params.category);
    if (params.unread) qs.set('unread', '1');
    if (params.limit) qs.set('limit', params.limit);
    if (params.offset) qs.set('offset', params.offset);
    const q = qs.toString();
    return request(`/notifications${q ? '?' + q : ''}`);
}

/**
 * Mark a single notification as read.
 *
 * @param {string|number} id Notification id.
 * @returns {Promise<*>} Result payload.
 */
export async function markNotificationRead(id) {
    return request(`/notifications/${id}/read`, { method: 'POST' });
}

/**
 * Mark all notifications as read.
 *
 * @returns {Promise<*>} Result payload.
 */
export async function markAllNotificationsRead() {
    return request('/notifications/read-all', { method: 'POST' });
}

/**
 * Delete a notification.
 *
 * @param {string|number} id Notification id.
 * @returns {Promise<*>} Result payload.
 */
export async function deleteNotification(id) {
    return request(`/notifications/${id}`, { method: 'DELETE' });
}

/**
 * Clear all notifications.
 *
 * @returns {Promise<*>} Result payload.
 */
export async function clearAllNotifications() {
    return request('/notifications/clear', { method: 'POST' });
}