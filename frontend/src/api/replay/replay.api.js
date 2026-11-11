/**
 * Replay API module.
 *
 * Historical replay control endpoints.
 */
import { request } from '../__BASE_API_CLIENT__.js';

/**
 * Fetch the current replay status.
 *
 * @returns {Promise<*>} Replay status payload.
 */
export async function getReplayStatus() {
    return request('/replay/status');
}

/**
 * Start replay.
 *
 * @returns {Promise<*>} Replay status payload.
 */
export async function startReplay() {
    return request('/replay/start', { method: 'POST' });
}

/**
 * Pause replay.
 *
 * @returns {Promise<*>} Replay status payload.
 */
export async function pauseReplay() {
    return request('/replay/pause', { method: 'POST' });
}

/**
 * Resume replay.
 *
 * @returns {Promise<*>} Replay status payload.
 */
export async function resumeReplay() {
    return request('/replay/resume', { method: 'POST' });
}

/**
 * Stop replay.
 *
 * @returns {Promise<*>} Replay status payload.
 */
export async function stopReplay() {
    return request('/replay/stop', { method: 'POST' });
}

/**
 * Restart replay from the beginning.
 *
 * @returns {Promise<*>} Replay status payload.
 */
export async function restartReplay() {
    return request('/replay/restart', { method: 'POST' });
}

/**
 * Set the replay speed.
 *
 * @param {number} speed Replay speed multiplier.
 * @returns {Promise<*>} Replay status payload.
 */
export async function setReplaySpeed(speed) {
    return request('/replay/speed', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ speed }) });
}

/**
 * Seek replay to a timestamp.
 *
 * @param {number} timestampMs Target timestamp (epoch ms).
 * @returns {Promise<*>} Replay status payload.
 */
export async function seekReplay(timestampMs) {
    return request('/replay/seek', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ timestampMs }) });
}