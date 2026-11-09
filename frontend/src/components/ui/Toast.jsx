/**
 * Toast — auto-dismissing notification stack.
 *
 * Reads notifications from Redux and renders each as a toast with a
 * subtle GSAP entrance.
 */
import { useEffect, useRef } from 'react';
import { useAppSelector, useAppDispatch } from '../../app/store/hooks';
import { selectAllNotifications, removeNotification, } from '../../features/notifications/notificationsSlice';
import gsap from 'gsap';
const typeStyles = {
    success: 'text-[var(--ok)]',
    error: 'text-[var(--bad)]',
    warning: 'text-[var(--gold)]',
    info: 'text-[var(--acc)]',
};
const typeIcons = {
    success: '✓',
    error: '✕',
    warning: '⚠',
    info: 'ℹ',
};
export function Toast({ duration = 5000, maxVisible = 5 }) {
    const notifications = useAppSelector(selectAllNotifications);
    const dispatch = useAppDispatch();
    const visible = notifications.slice(0, maxVisible);
    return (<div className="pointer-events-none fixed right-4 top-4 z-50 flex flex-col gap-2 sm:right-5 sm:top-5">
      {visible.map((notification) => (<ToastItemInner key={notification.id} type={notification.type} title={notification.title} message={notification.message} duration={duration} onDismiss={() => dispatch(removeNotification(notification.id))}/>))}
    </div>);
}
function ToastItemInner({ type, title, message, duration, onDismiss }) {
    const ref = useRef(null);
    useEffect(() => {
        const timer = setTimeout(onDismiss, duration);
        return () => clearTimeout(timer);
    }, [duration, onDismiss]);
    useEffect(() => {
        const el = ref.current;
        if (!el)
            return;
        const tween = gsap.fromTo(el, { autoAlpha: 0, x: 16 }, { autoAlpha: 1, x: 0, duration: 0.3, ease: 'power2.out' });
        return () => {
            tween.kill();
        };
    }, []);
    return (<div ref={ref} className="pointer-events-auto flex w-[19rem] items-start gap-2.5 rounded-2xl border border-[var(--line)] bg-[var(--card)] p-3 shadow-[var(--shadow)]" role="alert">
      <span className={`mt-0.5 text-sm font-semibold leading-none ${typeStyles[type]}`}>
        {typeIcons[type]}
      </span>
      <div className="min-w-0 flex-1">
        <p className="text-[12.5px] font-semibold text-[var(--ink)]">{title}</p>
        <p className="mt-0.5 text-[11.5px] text-[var(--mute)]">{message}</p>
      </div>
      <button onClick={onDismiss} className="shrink-0 text-xs text-[var(--ink-faint)] transition-colors hover:text-[var(--ink)]" aria-label="Dismiss">
        ✕
      </button>
    </div>);
}
