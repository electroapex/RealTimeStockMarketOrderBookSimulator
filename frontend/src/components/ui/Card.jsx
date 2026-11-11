/**
 * Card — quiet surface container for grouping related content.
 *
 * Used sparingly: only where wrapping improves information grouping.
 */
const PADDING_CLASSES = {
  none: "p-0",
  compact: "p-4",
  normal: "p-5",
};

export function Card({
  title,
  description,
  action,
  padding = "normal",
  children,
  className = "",
}) {
  const hasHeader = title || description || action;
  return (
    <section
      className={`rounded-2xl border border-[var(--line)] bg-[var(--card)] shadow-[var(--shadow)] transition-colors hover:border-[var(--gold)] card-accent ${className}`}
    >
      {hasHeader && (
        <div className="flex items-center justify-between gap-3 border-b border-[var(--line)] px-5 py-4">
          <div className="min-w-0">
            {title && (
              <h2 className="truncate font-display text-[15px] font-bold tracking-tight text-[var(--ink)]">
                {title}
              </h2>
            )}
            {description && (
              <p className="mt-0.5 truncate text-[12.5px] text-[var(--mute)]">
                {description}
              </p>
            )}
          </div>
          {action && <div className="shrink-0">{action}</div>}
        </div>
      )}
      <div className={PADDING_CLASSES[padding]}>{children}</div>
    </section>
  );
}
