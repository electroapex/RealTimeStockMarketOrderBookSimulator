/**
 * Replay slice helper functions.
 */

/**
 * Apply a replay status payload to state.
 *
 * @param {object} state Immer draft state.
 * @param {object} status Replay status payload.
 */
export function applyStatus(state, status) {
    state.status = status;
    state.error = null;
}