/**
 * PageHeader — restrained page title, supporting description and actions.
 *
 * Establishes context without dominating the screen.
 */
export function PageHeader({ title, description, action }) {
    return (<div className="flex flex-wrap items-end justify-between gap-3">
      <div>
        <h1 className="font-display text-[22px] font-bold tracking-tight text-[var(--ink)]">{title}</h1>
        {description && (<p className="mt-1 text-[13px] text-[var(--mute)]">{description}</p>)}
      </div>
      {action && <div className="shrink-0">{action}</div>}
    </div>);
}
