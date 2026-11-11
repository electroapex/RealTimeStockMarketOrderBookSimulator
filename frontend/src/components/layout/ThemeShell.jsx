/**
 * Applies the Redux-backed theme to a wrapper element so the rest of the
 * tree inherits the correct CSS custom properties without touching the DOM
 * directly (React-driven `data-theme`).
 */
import { useAppSelector } from "../../app/store/hooks";
import { selectTheme } from "../../pages/settings/preferencesSlice";

export function ThemeShell({ children }) {
  const theme = useAppSelector(selectTheme);

  return (
    <div data-theme={theme} className="contents">
      {children}
    </div>
  );
}
