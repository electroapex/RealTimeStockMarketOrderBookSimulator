/**
 * Modal — dialog overlay.
 */
import { useEffect } from 'react';
import { createPortal } from 'react-dom';
const maxWidthClasses = {
    sm: 'max-w-sm',
    md: 'max-w-lg',
    lg: 'max-w-2xl',
    full: 'max-w-[95vw]',
};
export function Modal({ isOpen, onClose, title, children, maxWidth = 'md' }) {
    useEffect(() => {
        if (!isOpen)
            return;
        function handleKeyDown(e) {
            if (e.key === 'Escape')
                onClose();
        }
        window.addEventListener('keydown', handleKeyDown);
        return () => window.removeEventListener('keydown', handleKeyDown);
    }, [isOpen, onClose]);
    if (!isOpen)
        return null;
    return createPortal((<div className="fixed inset-0 z-[100] flex items-center justify-center bg-[rgba(0,0,0,0.5)] p-4" onClick={onClose}>
      <div className={`relative z-[110] w-full ${maxWidthClasses[maxWidth]} rounded-2xl border border-[var(--line)] bg-[var(--card)] shadow-[var(--shadow)]`} onClick={(e) => e.stopPropagation()} role="dialog" aria-modal="true">
        {title && (<div className="flex items-center justify-between border-b border-[var(--line)] px-5 py-3.5">
            <h2 className="font-display text-[15px] font-bold text-[var(--ink)]">{title}</h2>
            <button onClick={onClose} className="rounded-[10px] p-1.5 text-[var(--ink-faint)] transition-colors hover:bg-[var(--bg2)] hover:text-[var(--ink)] focus-visible:outline-2 focus-visible:outline-[var(--gold)]" aria-label="Close dialog">
              <svg className="h-4 w-4" fill="none" viewBox="0 0 24 24" strokeWidth={1.8} stroke="currentColor">
                <path strokeLinecap="round" strokeLinejoin="round" d="M6 18 18 6M6 6l12 12"/>
              </svg>
            </button>
          </div>)}
        <div className="p-5">{children}</div>
      </div>
    </div>), document.body);
}
