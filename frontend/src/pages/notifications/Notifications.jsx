import { useEffect, useState } from 'react';
import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { fetchNotifications, markNotificationReadThunk, markAllNotificationsReadThunk, deleteNotificationThunk, clearAllNotificationsThunk } from './notificationsSlice';
import { selectAllNotifications, selectUnreadCount } from './notificationsSlice';
import { PageHeader } from '../../components/ui/PageHeader';
import { Card } from '../../components/ui/Card';
import { Button } from '../../components/ui/Button';
import { Modal } from '../../components/ui/Modal';
import { formatTime } from '../../utils/format/formatTime';

const CATEGORIES = ['All', 'Trades', 'Account', 'Watchlist', 'System'];

function iconFor(n) {
    const type = (n.eventType || '').toLowerCase();
    if (type.includes('buy')) return '↑';
    if (type.includes('sell') || type.includes('stop') || type.includes('liquidat')) return '↓';
    if (type.includes('balance')) return '$';
    if (type.includes('watchlist') || type.includes('price.alert')) return '★';
    if (type.includes('rejected') || type.includes('failed')) return '!';
    return '•';
}

function colorFor(n) {
    const type = (n.eventType || '').toLowerCase();
    if (type.includes('buy') || type.includes('profit') || type.includes('balance.updated')) return 'text-[var(--ok)]';
    if (type.includes('sell') || type.includes('stop') || type.includes('liquidat') || type.includes('rejected') || type.includes('failed')) return 'text-[var(--bad)]';
    return 'text-[var(--mute)]';
}

export default function Notifications() {
    const dispatch = useAppDispatch();
    const notifications = useAppSelector(selectAllNotifications);
    const unread = useAppSelector(selectUnreadCount);
    const [tab, setTab] = useState('All');
    const [confirmClear, setConfirmClear] = useState(false);

    useEffect(() => { dispatch(fetchNotifications()); }, [dispatch]);

    const filtered = tab === 'All' ? notifications : notifications.filter((n) => n.category === tab.toLowerCase());

    return (
        <div className="space-y-6">
            <PageHeader title="Notifications" description="Your in-app notification center." />

            <div className="flex flex-wrap items-center justify-between gap-3">
                <div className="flex flex-wrap gap-1">
                    {CATEGORIES.map((c) => (
                        <button key={c} type="button" onClick={() => setTab(c)}
                            className={`rounded-lg px-3 py-1.5 text-[12.5px] font-semibold transition-all ${tab === c ? 'bg-[var(--gold)] text-[#1a1405]' : 'border border-[var(--line)] text-[var(--mute)] hover:text-[var(--ink)]'}`}>
                            {c}
                        </button>
                    ))}
                </div>
                <div className="flex gap-2">
                    <Button size="sm" variant="secondary" onClick={() => dispatch(markAllNotificationsReadThunk())} disabled={unread === 0}>
                        Mark all read
                    </Button>
                    <Button size="sm" variant="danger" onClick={() => setConfirmClear(true)} disabled={notifications.length === 0}>
                        Clear all
                    </Button>
                </div>
            </div>

            <Card title="Notifications" description={`${unread} unread · ${notifications.length} total`}>
                {filtered.length === 0 ? (
                    <p className="py-10 text-center text-[13px] text-[var(--mute)]">No notifications.</p>
                ) : (
                    <ul className="divide-y divide-[var(--line)]">
                        {filtered.map((n) => (
                            <li key={n.id} className={`flex items-start gap-3 px-2 py-3 ${n.read ? 'opacity-60' : ''}`}>
                                <span className={`mt-0.5 text-[16px] ${colorFor(n)}`}>{iconFor(n)}</span>
                                <div className="min-w-0 flex-1">
                                    <div className="flex items-center gap-2">
                                        <p className="text-[13px] font-semibold text-[var(--ink)]">{n.title}</p>
                                        {!n.read && <span className="h-2 w-2 rounded-full bg-[var(--bad)]" />}
                                    </div>
                                    <p className="mt-0.5 whitespace-pre-line text-[12px] text-[var(--mute)]">{n.message}</p>
                                    <p className="mt-1 text-[10.5px] text-[var(--ink-faint)]">{n.category} · {formatTime(n.timestamp)}</p>
                                </div>
                                <div className="flex shrink-0 gap-1">
                                    {!n.read && (
                                        <Button size="sm" variant="ghost" onClick={() => dispatch(markNotificationReadThunk(n.id))}>Read</Button>
                                    )}
                                    <Button size="sm" variant="ghost" onClick={() => dispatch(deleteNotificationThunk(n.id))}>Delete</Button>
                                </div>
                            </li>
                        ))}
                    </ul>
                )}
            </Card>

            <Modal isOpen={confirmClear} onClose={() => setConfirmClear(false)} title="Clear all notifications?">
                <p className="text-[13px] text-[var(--mute)]">This will permanently delete all notifications.</p>
                <div className="mt-4 flex justify-end gap-2">
                    <Button variant="secondary" size="sm" onClick={() => setConfirmClear(false)}>Cancel</Button>
                    <Button variant="danger" size="sm" onClick={() => { dispatch(clearAllNotificationsThunk()); setConfirmClear(false); }}>Clear all</Button>
                </div>
            </Modal>
        </div>
    );
}