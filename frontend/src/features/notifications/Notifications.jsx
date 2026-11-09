import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { selectAllNotifications, markAllAsRead, clearAll, removeNotification } from './notificationsSlice';
import { PageHeader } from '../../components/ui/PageHeader';
import { Card } from '../../components/ui/Card';
export default function Notifications() {
    const dispatch = useAppDispatch();
    const notifications = useAppSelector(selectAllNotifications);
    return (<div className="space-y-6">
      <div className="flex flex-col sm:flex-row sm:items-end justify-between gap-4">
        <PageHeader title="Notifications" description="System alerts, trade executions, and account updates."/>

        {notifications.length > 0 && (<div className="flex gap-2">
            <button onClick={() => dispatch(markAllAsRead())} className="rounded-[10px] border border-[var(--line)] bg-[var(--card)] px-4 py-2.5 text-[13px] font-semibold text-[var(--ink)] transition-all hover:border-[var(--gold)] hover:text-[var(--gold)] active:scale-[0.98]">
              Mark All Read
            </button>
            <button onClick={() => dispatch(clearAll())} className="rounded-[10px] border border-[var(--bad)]/30 bg-[color-mix(in_srgb,var(--bad)_8%,transparent)] px-4 py-2.5 text-[13px] font-semibold text-[var(--bad)] transition-all hover:bg-[color-mix(in_srgb,var(--bad)_15%,transparent)] active:scale-[0.98]">
              Clear All
            </button>
          </div>)}
      </div>

      <Card>
        {notifications.length === 0 ? (<div className="flex flex-col items-center justify-center py-12 text-center">
            <div className="mb-4 flex h-16 w-16 items-center justify-center rounded-full bg-[var(--bg2)] text-2xl">
              📭
            </div>
            <h3 className="mb-2 font-display text-lg font-bold text-[var(--ink)]">No notifications</h3>
            <p className="text-sm text-[var(--mute)]">
              You're all caught up! New alerts will appear here.
            </p>
          </div>) : (<div className="flex flex-col gap-2">
            {notifications.map((n) => {
                const date = new Date(n.timestamp);
                return (<div key={n.id} className={`group relative flex items-start gap-4 rounded-2xl border p-4 transition-all duration-200 ${n.read
                        ? 'border-[var(--line)] bg-[var(--bg2)]'
                        : 'border-[var(--gold)]/30 bg-[color-mix(in_srgb,var(--gold)_5%,transparent)] shadow-[inset_2px_0_0_0_var(--gold)]'}`}>
                  <div className="flex-1">
                    <div className="flex items-center justify-between">
                      <h4 className={`text-[14px] font-semibold ${!n.read ? 'text-[var(--ink)]' : 'text-[var(--mute)]'}`}>
                        {n.title}
                      </h4>
                      <span className="text-[11px] font-mono text-[var(--ink-faint)]">
                        {date.toLocaleString()}
                      </span>
                    </div>
                    <p className={`mt-1 text-[13px] ${!n.read ? 'text-[var(--mute)]' : 'text-[var(--ink-faint)]'}`}>
                      {n.message}
                    </p>
                  </div>

                  <button onClick={() => dispatch(removeNotification(n.id))} className="flex h-8 w-8 items-center justify-center rounded-[10px] border border-[var(--line)] text-[var(--ink-faint)] opacity-0 transition-all hover:border-[var(--bad)] hover:text-[var(--bad)] group-hover:opacity-100">
                    <svg className="h-4 w-4" fill="none" viewBox="0 0 24 24" stroke="currentColor">
                      <path strokeLinecap="round" strokeLinejoin="round" strokeWidth={2} d="M6 18L18 6M6 6l12 12"/>
                    </svg>
                  </button>
                </div>);
            })}
          </div>)}
      </Card>
    </div>);
}
