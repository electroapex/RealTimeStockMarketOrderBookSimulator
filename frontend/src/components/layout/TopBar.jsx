/**
 * TopBar — minimal global header.
 *
 * Shows only the current page context and a small set of genuinely
 * global controls: search, notifications, theme, user. Nothing else.
 */
import { selectDataSourceLabel } from "../../pages/market-data/marketDataModeSlice";
import { useState, useEffect, useRef } from "react";
import { useLocation, useNavigate } from "react-router-dom";
import { useAppSelector, useAppDispatch } from "../../app/store/hooks";
import {
  selectAllNotifications,
  selectUnreadCount,
  markAllNotificationsReadThunk,
  markNotificationReadThunk,
  fetchNotifications,
} from "../../pages/notifications/notificationsSlice";
import { ThemeToggle } from "../ui/ThemeToggle";
const ROUTE_TITLES = {
  "/": "Dashboard",
  "/markets": "Markets",
  "/trading": "Trading",
  "/order-book": "Order Book",
  "/watchlist": "Watchlist",
  "/activity": "Market Activity",
  "/analytics": "Analytics",
  "/orders/open": "Open Orders",
  "/history/trades": "Trade History",
  "/portfolio": "Portfolio",
  "/portfolio/positions": "Positions",
  "/notifications": "Notifications",
  "/settings": "Settings",
};

/** Icon and colour for a notification, based on the backend event type. */
function notificationStyle(notification) {
  const event = String(notification.eventType || notification.category || "").toLowerCase();
  if (event.includes("rejected") || event.includes("sl.triggered") || event.includes("loss")) {
    return { glyph: "✕", tone: "text-[var(--bad)]" };
  }
  if (event.includes("sell") || event.includes("stop")) {
    return { glyph: "↓", tone: "text-[var(--bad)]" };
  }
  if (event.includes("buy") || event.includes("tp.triggered") || event.includes("profit")) {
    return { glyph: "↑", tone: "text-[var(--ok)]" };
  }
  if (event.includes("balance") || event.includes("fund")) {
    return { glyph: "$", tone: "text-[var(--acc)]" };
  }
  if (event.includes("alert") || event.includes("watchlist")) {
    return { glyph: "★", tone: "text-[var(--acc)]" };
  }
  return { glyph: "ℹ", tone: "text-[var(--acc)]" };
}

export function TopBar({ onMenuToggle }) {
  const location = useLocation();
  const navigate = useNavigate();

  const dispatch = useAppDispatch();
  const notifications = useAppSelector(selectAllNotifications);
  const unreadCount = useAppSelector(selectUnreadCount);
  const dataSource = useAppSelector(selectDataSourceLabel);

  const [query, setQuery] = useState("");
  const [notifOpen, setNotifOpen] = useState(false);
  const notifRef = useRef(null);

  useEffect(() => {
    dispatch(fetchNotifications());
  }, [dispatch]);

  // Close the notification panel on any click outside it, or on Escape.
  useEffect(() => {
    if (!notifOpen) return undefined;
    function handlePointerDown(event) {
      if (notifRef.current && !notifRef.current.contains(event.target)) {
        setNotifOpen(false);
      }
    }
    function handleKeyDown(event) {
      if (event.key === "Escape") setNotifOpen(false);
    }
    document.addEventListener("pointerdown", handlePointerDown);
    document.addEventListener("keydown", handleKeyDown);
    return () => {
      document.removeEventListener("pointerdown", handlePointerDown);
      document.removeEventListener("keydown", handleKeyDown);
    };
  }, [notifOpen]);

  const pageTitle = location.pathname.startsWith("/instrument/")
    ? "Instrument"
    : (ROUTE_TITLES[location.pathname] ?? "StockSim");

  function handleSearch(e) {
    e.preventDefault();
    navigate(
      `/markets${query.trim() ? `?q=${encodeURIComponent(query.trim())}` : ""}`,
    );
  }
  return (
    <header className="relative z-30 mx-4 mt-4 flex h-14 shrink-0 items-center gap-3 rounded-2xl border border-[var(--line)] bg-[var(--card)] px-4 shadow-[var(--shadow)] backdrop-blur-md lg:mx-8 lg:mt-6">
      <div className="flex min-w-0 items-center gap-3">
        <button
          onClick={onMenuToggle}
          className="rounded-[10px] p-2 text-[var(--mute)] transition-colors hover:bg-[var(--bg2)] hover:text-[var(--ink)] lg:hidden"
          aria-label="Toggle navigation menu"
        >
          <svg
            className="h-5 w-5"
            fill="none"
            viewBox="0 0 24 24"
            strokeWidth={1.8}
            stroke="currentColor"
          >
            <path
              strokeLinecap="round"
              strokeLinejoin="round"
              d="M3.75 6.75h16.5M3.75 12h16.5m-16.5 5.25h16.5"
            />
          </svg>
        </button>
        <div className="flex min-w-0 items-baseline gap-2">
          <span className="hidden text-[12px] font-medium text-[var(--ink-faint)] sm:inline">
            StockSim
          </span>
          <span className="hidden text-[var(--ink-faint)] sm:inline">/</span>
          <h1 className="truncate font-display text-[15px] font-bold tracking-tight text-[var(--ink)]">
            {pageTitle}
          </h1>
        </div>
      </div>

      <div className="ml-auto flex items-center gap-1.5">
        <form onSubmit={handleSearch} className="relative">
          <svg
            className="pointer-events-none absolute left-2.5 top-1/2 h-4 w-4 -translate-y-1/2 text-[var(--ink-faint)]"
            fill="none"
            viewBox="0 0 24 24"
            strokeWidth={2}
            stroke="currentColor"
          >
            <path
              strokeLinecap="round"
              strokeLinejoin="round"
              d="m21 21-5.197-5.197m0 0A7.5 7.5 0 1 0 5.196 5.196a7.5 7.5 0 0 0 10.607 10.607Z"
            />
          </svg>
          <input
            type="search"
            value={query}
            onChange={(e) => setQuery(e.target.value)}
            placeholder="Search markets..."
            aria-label="Search markets"
            className="w-36 rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] py-2 pl-9 pr-4 text-[13px] text-[var(--ink)] placeholder:text-[var(--ink-faint)] transition-all focus:w-56 focus:border-[var(--gold)] focus:outline-none focus:ring-[3px] focus:ring-[rgba(226,192,122,0.18)] md:w-48 md:focus:w-64"
          />
        </form>

        <div ref={notifRef} className="relative ml-1">
          <button
            onClick={() => setNotifOpen((prev) => !prev)}
            className="relative rounded-[10px] p-2 text-[var(--mute)] transition-colors hover:bg-[var(--bg2)] hover:text-[var(--ink)]"
            aria-label="Notifications"
            title="Notifications"
          >
            <svg
              className="h-5 w-5"
              fill="none"
              viewBox="0 0 24 24"
              strokeWidth={1.7}
              stroke="currentColor"
            >
              <path
                strokeLinecap="round"
                strokeLinejoin="round"
                d="M14.857 17.082a23.848 23.848 0 0 0 5.454-1.31A8.967 8.967 0 0 1 18 9.75V9A6 6 0 0 0 6 9v.75a8.967 8.967 0 0 1-2.312 6.022c1.733.64 3.56 1.085 5.455 1.31m5.714 0a24.255 24.255 0 0 1-5.714 0m5.714 0a3 3 0 1 1-5.714 0"
              />
            </svg>
            {unreadCount > 0 && (
              <span className="absolute right-0.5 top-0.5 flex h-4 min-w-4 items-center justify-center rounded-full bg-[var(--bad)] px-1 text-[10px] font-bold text-white">
                {unreadCount}
              </span>
            )}
          </button>

          {notifOpen && (
            <>
              <div className="absolute right-0 top-full z-50 mt-2 w-80 rounded-2xl border border-[var(--line)] bg-[var(--card)] shadow-[var(--shadow)]">
                <div className="flex items-center justify-between border-b border-[var(--line)] px-4 py-2.5">
                  <h2 className="font-display text-[13px] font-bold text-[var(--ink)]">
                    Notifications
                  </h2>
                  {unreadCount > 0 && (
                    <button
                      onClick={() => dispatch(markAllNotificationsReadThunk())}
                      className="text-[11.5px] font-semibold text-[var(--acc)] hover:text-[var(--gold2)] transition-colors"
                    >
                      Mark all read
                    </button>
                  )}
                </div>
                <div className="max-h-72 overflow-y-auto scrollbar-none">
                  {notifications.length === 0 ? (
                    <p className="px-4 py-8 text-center text-[12px] text-[var(--mute)]">
                      No notifications yet.
                    </p>
                  ) : (
                    <ul className="divide-y divide-[var(--line)]">
                      {notifications.slice(0, 8).map((n) => {
                        const style = notificationStyle(n);
                        return (
                          <li
                            key={n.id}
                            className="flex items-start gap-2.5 px-4 py-2.5 cursor-pointer hover:bg-[var(--bg2)]"
                            onClick={() => {
                              if (!n.read) dispatch(markNotificationReadThunk(n.id));
                            }}
                          >
                            <span
                              className={`mt-0.5 text-[13px] font-semibold leading-none ${n.read ? "text-[var(--mute)]" : style.tone}`}
                            >
                              {style.glyph}
                            </span>
                            <div className="min-w-0 flex-1">
                              <p className={`truncate text-[12.5px] ${n.read ? "font-medium text-[var(--mute)]" : "font-semibold text-[var(--ink)]"}`}>
                                {n.title}
                              </p>
                              <p className="mt-0.5 line-clamp-2 text-[11.5px] text-[var(--mute)]">
                                {n.message}
                              </p>
                            </div>
                            {!n.read && (
                              <span className="mt-1.5 h-1.5 w-1.5 shrink-0 rounded-full bg-[var(--acc)]" aria-label="Unread" />
                            )}
                          </li>
                        );
                      })}
                    </ul>
                  )}
                </div>
                <button
                  type="button"
                  onClick={() => {
                    setNotifOpen(false);
                    navigate("/notifications");
                  }}
                  className="w-full border-t border-[var(--line)] px-4 py-2.5 text-[11.5px] font-semibold text-[var(--acc)] transition-colors hover:text-[var(--gold2)]"
                >
                  View all notifications
                </button>
              </div>
            </>
          )}
        </div>

        <span
          className="hidden rounded-full border border-[var(--line)] bg-[var(--bg2)] px-2.5 py-1 text-[11px] font-semibold text-[var(--mute)] md:inline"
          title="Source of the prices shown in the app"
        >
          {dataSource}
        </span>
        <ThemeToggle />

        <div className="ml-1 flex h-8 w-8 items-center justify-center rounded-full bg-gradient-to-br from-[var(--gold)] to-[var(--acc)] text-[11px] font-bold text-[#1a1405]">
          TR
        </div>
      </div>
    </header>
  );
}
