/**
 * Tabs — understated segmented control.
 */
export function Tabs({ value, onChange, tabs, className = '' }) {
    return (<div className={`inline-flex items-center gap-1 rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] p-1 ${className}`} role="tablist">
      {tabs.map((tab) => {
            const isActive = tab.value === value;
            return (<button key={tab.value} role="tab" aria-selected={isActive} onClick={() => onChange(tab.value)} className={`rounded-lg px-4 py-1.5 text-[13px] font-semibold transition-all duration-200 ${isActive
                    ? 'bg-[var(--gold)] text-[#1a1405] shadow-sm'
                    : 'text-[var(--mute)] hover:text-[var(--ink)] hover:bg-[var(--card2)]'}`}>
            {tab.label}
          </button>);
        })}
    </div>);
}
