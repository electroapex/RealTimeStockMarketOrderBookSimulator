/**
 * Theme Hook — strictly manages Light and Dark mode.
 *
 * The theme lives in Redux (preferences.theme), so every component that uses
 * this hook sees the same value. The hook applies it to <html data-theme> and
 * persists it in localStorage.
 */
import { useEffect, useCallback } from 'react';
import { useAppDispatch, useAppSelector } from '../app/store/hooks';
import { selectTheme, setTheme as setThemeAction } from '../pages/settings/preferencesSlice';
import { THEME_STORAGE_KEY } from '../pages/settings/utils/preferencesUtils.js';

export function useTheme() {
    const dispatch = useAppDispatch();
    const theme = useAppSelector(selectTheme);

    useEffect(() => {
        // Apply the theme to <html> so the CSS variables (defined on :root and
        // [data-theme="light"]) cascade to every element, including <body>.
        try {
            document.documentElement.setAttribute('data-theme', theme);
            localStorage.setItem(THEME_STORAGE_KEY, theme);
        }
        catch {
            // ignore
        }
    }, [theme]);

    const setTheme = useCallback((value) => dispatch(setThemeAction(value)), [dispatch]);
    const toggleTheme = useCallback(
        () => dispatch(setThemeAction(theme === 'dark' ? 'light' : 'dark')),
        [dispatch, theme],
    );
    return { theme, setTheme, toggleTheme };
}
