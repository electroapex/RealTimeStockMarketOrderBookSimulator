/**
 * Preferences slice — manages application settings.
 *
 * Stores theme ('light' | 'dark'), display preferences, and notification settings.
 */
import { createSlice } from '@reduxjs/toolkit';

export const THEME_STORAGE_KEY = 'stocksim_theme';

/** Restore the saved theme before the first render so it never flashes. */
function storedTheme() {
    try {
        const stored = localStorage.getItem(THEME_STORAGE_KEY);
        if (stored === 'light' || stored === 'dark') return stored;
    }
    catch {
        // localStorage may be unavailable (private mode); fall back to dark.
    }
    return 'dark';
}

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
