/**
 * EmptyState — quiet placeholder for empty views.
 */
export function EmptyState({ icon, title, description, action, className = '', }) {
    return (<div className={`flex flex-col items-center justify-center px-6 py-14 text-center ${className}`}>
      {icon && (<div className="mb-3 text-[var(--ink-faint)] [&>svg]:h-7 [&>svg]:w-7">{icon}</div>)}
      <h3 className="font-display text-[15px] font-bold text-[var(--ink)]">{title}</h3>
      {description && (<p className="mt-1 max-w-sm text-[12.5px] text-[var(--mute)]">{description}</p>)}
      {action && <div className="mt-4">{action}</div>}
    </div>);
}
