/**
 * Application shell — sidebar, minimal header, and the routed viewport.
 */
import { useState } from "react";
import { Outlet } from "react-router-dom";
import { Sidebar } from "./Sidebar";
import { TopBar } from "./TopBar";
import { MobileNav } from "./MobileNav";
import { PageTransition } from "./PageTransition";
import { useAppDispatch, useAppSelector } from "../../app/store/hooks";
import { loadInitialData } from "../../pages/realtime/loadInitialData";

export function AppLayout() {
  const [mobileSidebarOpen, setMobileSidebarOpen] = useState(false);

  const dispatch = useAppDispatch();

  const initialLoad = useAppSelector((s) => s.realtime.initialLoad);
  const loadError = useAppSelector((s) => s.realtime.loadError);
  return (
    <div className="flex h-screen w-full overflow-hidden bg-transparent text-[var(--ink)]">
      <Sidebar
        isOpen={mobileSidebarOpen}
        onClose={() => setMobileSidebarOpen(false)}
      />

      <div className="flex min-w-0 flex-1 flex-col lg:pl-6">
        <TopBar onMenuToggle={() => setMobileSidebarOpen((prev) => !prev)} />

        <main className="flex-1 overflow-y-auto px-4 pb-24 pt-6 lg:px-8 lg:pb-8">
          <div className="mx-auto max-w-6xl">
            {initialLoad === "error" ? (
              <div
                role="alert"
                className="mx-auto mt-16 max-w-md rounded-2xl border border-[var(--line)]
                        bg-[var(--card)] p-8 text-center shadow-[var(--shadow)]"
              >
                <h2 className="font-display text-lg font-bold text-[var(--ink)]">
                  Cannot load data
                </h2>
                <p className="mt-2 text-[13px] text-[var(--mute)]">
                  {loadError}
                </p>
                <p className="mt-1 text-[12px] text-[var(--ink-faint)]">
                  Retrying automatically every few seconds.
                </p>
                <button
                  onClick={() => dispatch(loadInitialData())}
                  className="mt-5 rounded-[10px] bg-[var(--gold)] px-4 py-2 text-[13px] font-bold
                                    text-[#1a1405]"
                >
                  Retry now
                </button>
              </div>
            ) : (
              <PageTransition>
                <Outlet />
              </PageTransition>
            )}
          </div>
        </main>
      </div>

      <MobileNav />
    </div>
  );
}
