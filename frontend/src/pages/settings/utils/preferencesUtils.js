/**
 * Preferences helper functions.
 */
export const THEME_STORAGE_KEY = 'stocksim_theme';

/**
 * Restore the saved theme before the first render.
 *
 * @returns {'light'|'dark'}
 */
export function storedTheme() {
    try {
        const stored = localStorage.getItem(THEME_STORAGE_KEY);
        if (stored === 'light' || stored === 'dark') return stored;
    } catch {
        // localStorage may be unavailable (private mode); fall back to dark.
    }
    return 'dark';
}