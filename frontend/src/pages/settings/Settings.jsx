import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { selectCompactMode, selectShowNotifications, setCompactMode, setShowNotifications } from './preferencesSlice';
import { PageHeader } from '../../components/ui/PageHeader';
import { selectDataSourceLabel } from '../market-data/marketDataModeSlice';
import { useTheme } from '../../hooks/useTheme';
import { Card } from '../../components/ui/Card';
export default function Settings() {
    const dispatch = useAppDispatch();
    const { theme, setTheme } = useTheme();
    const compactMode = useAppSelector(selectCompactMode);
    const showNotifications = useAppSelector(selectShowNotifications);
    const dataSource = useAppSelector(selectDataSourceLabel);
    const marketStatus = useAppSelector((s) => s.marketDataMode.status);
    const database = useAppSelector((s) => s.marketDataMode.database);
    const wsStatus = useAppSelector((s) => s.realtime.status);
    return (<div className="space-y-6 max-w-4xl mx-auto">
      <PageHeader title="Settings" description="Configure your simulator preferences and display options."/>

      <div className="grid gap-6">
        <Card title="Appearance">
          <div className="space-y-6">
            <div className="flex items-center justify-between">
              <div>
                <h4 className="text-[14px] font-semibold text-[var(--ink)]">Application Theme</h4>
                <p className="text-[12.5px] text-[var(--mute)]">Select your preferred color scheme.</p>
              </div>
              <div className="flex rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] p-1">
                <button onClick={() => setTheme('light')} className={`px-4 py-1.5 rounded-lg text-[13px] font-semibold transition-all ${theme === 'light'
            ? 'bg-[var(--gold)] text-[#1a1405] shadow-sm'
            : 'text-[var(--mute)] hover:text-[var(--ink)]'}`}>
                  Light
                </button>
                <button onClick={() => setTheme('dark')} className={`px-4 py-1.5 rounded-lg text-[13px] font-semibold transition-all ${theme === 'dark'
            ? 'bg-[var(--gold)] text-[#1a1405] shadow-sm'
            : 'text-[var(--mute)] hover:text-[var(--ink)]'}`}>
                  Dark
                </button>
              </div>
            </div>

            <div className="flex items-center justify-between border-t border-dashed border-[var(--line)] pt-6">
              <div>
                <h4 className="text-[14px] font-semibold text-[var(--ink)]">Compact Data Grids</h4>
                <p className="text-[12.5px] text-[var(--mute)]">Reduce padding in tables to show more data.</p>
              </div>
              <button onClick={() => dispatch(setCompactMode(!compactMode))} className="toggle-switch" data-active={compactMode} role="switch" aria-checked={compactMode} aria-label="Toggle compact mode"/>
            </div>
          </div>
        </Card>

        <Card title="Notifications & Alerts">
          <div className="space-y-6">
            <div className="flex items-center justify-between">
              <div>
                <h4 className="text-[14px] font-semibold text-[var(--ink)]">System Notifications</h4>
                <p className="text-[12.5px] text-[var(--mute)]">Receive toast popups for order fills and rejections.</p>
              </div>
              <button onClick={() => dispatch(setShowNotifications(!showNotifications))} className="toggle-switch" data-active={showNotifications} role="switch" aria-checked={showNotifications} aria-label="Toggle notifications"/>
            </div>
          </div>
        </Card>

        <Card title="Data & connection status">
          <dl className="divide-y divide-[var(--line)]">
            {[['Market data', dataSource],
              ['Details', marketStatus?.description ?? '—'],
              ['Database', database ?? '—'],
              ['WebSocket', wsStatus]].map(([label, value]) => (<div key={label} className="flex items-center justify-between gap-4 py-2.5 first:pt-0 last:pb-0">
                <dt className="text-[12.5px] text-[var(--mute)]">{label}</dt>
                <dd className="text-right text-[13px] font-semibold text-[var(--ink)]">{value}</dd>
              </div>))}
          </dl>
          {marketStatus?.note && <p className="mt-3 text-[12px] text-[var(--ink-faint)]">{marketStatus.note}</p>}
        </Card>
      </div>
    </div>);
}
