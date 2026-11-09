/**
 * Input — text/number field with label, error and helper support.
 */
export function Input({ label, error, helperText, icon, className = '', id, ...rest }) {
    const inputId = id ?? (label ? label.toLowerCase().replace(/\s+/g, '-') : undefined);
    const hasError = Boolean(error);
    return (<div className="flex flex-col gap-1.5">
      {label && (<label htmlFor={inputId} className="text-[12.5px] font-medium text-[var(--ink-soft)]">
          {label}
        </label>)}
      <div className="relative">
        {icon && (<span className="pointer-events-none absolute left-3 top-1/2 -translate-y-1/2 text-[var(--ink-faint)] [&>svg]:h-4 [&>svg]:w-4">
            {icon}
          </span>)}
        <input id={inputId} className={`h-11 w-full rounded-[10px] border bg-[var(--bg2)] px-4 text-[14px] text-[var(--ink)] placeholder:text-[var(--ink-faint)] transition-all focus:border-[var(--gold)] focus:outline-none focus:ring-[3px] focus:ring-[rgba(226,192,122,0.18)] disabled:opacity-50 ${hasError
            ? 'border-[var(--bad)] focus:border-[var(--bad)] focus:ring-[rgba(255,143,122,0.18)]'
            : 'border-[var(--line)] hover:border-[var(--edge-strong)]'} ${icon ? 'pl-10' : ''} ${className}`} aria-invalid={hasError || undefined} aria-describedby={hasError ? `${inputId}-error` : helperText ? `${inputId}-helper` : undefined} {...rest}/>
      </div>
      {hasError && (<p id={`${inputId}-error`} className="text-[11.5px] font-medium text-[var(--bad)]">
          {error}
        </p>)}
      {!hasError && helperText && (<p id={`${inputId}-helper`} className="text-[11.5px] text-[var(--mute)]">
          {helperText}
        </p>)}
    </div>);
}
