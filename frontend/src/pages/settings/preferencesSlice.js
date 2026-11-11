/**
 * Preferences slice — manages application settings.
 *
 * Stores theme ('light' | 'dark'), display preferences, and notification settings.
 */
import { createSlice } from '@reduxjs/toolkit';
import { storedTheme } from './utils/preferencesUtils.js';

const initialState = {
    theme: storedTheme(),
    compactMode: false,
    showNotifications: true,
    defaultOrderType: 'limit',
    currency: 'USD',
};
const preferencesSlice = createSlice({
    name: 'preferences',
    initialState,
    reducers: {
        setTheme: (state, action) => {
            state.theme = action.payload;
        },
        setCompactMode: (state, action) => {
            state.compactMode = action.payload;
        },
        setShowNotifications: (state, action) => {
            state.showNotifications = action.payload;
        },
        setDefaultOrderType: (state, action) => {
            state.defaultOrderType = action.payload;
        },
        setCurrency: (state, action) => {
            state.currency = action.payload;
        },
    },
});
export const { setTheme, setCompactMode, setShowNotifications, setDefaultOrderType, setCurrency, } = preferencesSlice.actions;
export const preferencesReducer = preferencesSlice.reducer;
export const selectTheme = (state) => state.preferences.theme;
export const selectCompactMode = (state) => state.preferences.compactMode;
export const selectShowNotifications = (state) => state.preferences.showNotifications;

export default preferencesSlice.reducer;
