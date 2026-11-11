/**
 * Alert selectors.
 */
import { createSelector } from '@reduxjs/toolkit';
import { HashTable } from '../../../dsa/data-structures/hash-table/HashTable.js';
import { hashSymbol } from './alertsUtils.js';

/**
 * All alerts.
 *
 * @param {object} state Redux state.
 * @returns {Array}
 */
export const selectAlerts = (state) => state.alerts.items;

/**
 * Alerts indexed by symbol (O(1) average lookup per price tick).
 * Memoised on the alert list.
 */
export const selectAlertsIndex = createSelector([selectAlerts], (alerts) => {
    const index = new HashTable(hashSymbol, 64);
    for (const alert of alerts) {
        const existing = index.get(alert.symbol);
        if (existing) existing.push(alert);
        else index.set(alert.symbol, [alert]);
    }
    return index;
});