/**
 * Select — dropdown field with label.
 */
export function Select({ label, children, className = '', id, ...rest }) {
    const selectId = id ?? (label ? label.toLowerCase().replace(/\s+/g, '-') : undefined);
    return (<div className="flex flex-col gap-1.5">
      {label && (<label htmlFor={selectId} className="text-[12.5px] font-medium text-[var(--ink-soft)]">
          {label}
        </label>)}
      <div className="relative">
        <select id={selectId} className={`h-10 w-full appearance-none rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] pl-3 pr-8 text-[13px] text-[var(--ink)] transition-all hover:border-[var(--edge-strong)] focus:border-[var(--gold)] focus:outline-none focus:ring-[3px] focus:ring-[rgba(226,192,122,0.18)] disabled:opacity-50 ${className}`} {...rest}>
          {children}
        </select>
        <div className="pointer-events-none absolute right-2.5 top-1/2 -translate-y-1/2 text-[var(--ink-faint)]">
          <svg className="h-4 w-4" fill="none" viewBox="0 0 24 24" strokeWidth={1.8} stroke="currentColor">
            <path strokeLinecap="round" strokeLinejoin="round" d="m19.5 8.25-7.5 7.5-7.5-7.5"/>
          </svg>
        </div>
      </div>
    </div>);
}
