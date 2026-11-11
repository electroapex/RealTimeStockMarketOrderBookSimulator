/**
 * Badge — small status / contextual indicator.
 */
const VARIANT_CLASSES = {
  positive:
    "bg-[color-mix(in_srgb,var(--ok)_12%,transparent)] text-[var(--ok)] border-[color-mix(in_srgb,var(--ok)_30%,transparent)]",
  negative:
    "bg-[color-mix(in_srgb,var(--bad)_12%,transparent)] text-[var(--bad)] border-[color-mix(in_srgb,var(--bad)_30%,transparent)]",
  success:
    "bg-[color-mix(in_srgb,var(--ok)_12%,transparent)] text-[var(--ok)] border-[color-mix(in_srgb,var(--ok)_30%,transparent)]",
  danger:
    "bg-[color-mix(in_srgb,var(--bad)_12%,transparent)] text-[var(--bad)] border-[color-mix(in_srgb,var(--bad)_30%,transparent)]",
  warning:
    "bg-[color-mix(in_srgb,var(--gold)_12%,transparent)] text-[var(--gold)] border-[color-mix(in_srgb,var(--gold)_30%,transparent)]",
  info: "bg-[color-mix(in_srgb,var(--acc)_12%,transparent)] text-[var(--acc)] border-[color-mix(in_srgb,var(--acc)_30%,transparent)]",
  neutral: "bg-[var(--bg2)] text-[var(--mute)] border-[var(--line)]",
};

export function Badge({ variant = "neutral", children, className = "" }) {
  return (
    <span
      className={`inline-flex items-center gap-1 rounded-[99px] border px-2 py-0.5 text-[11px] font-semibold leading-none whitespace-nowrap tabular-nums select-none ${VARIANT_CLASSES[variant]} ${className}`}
    >
      {children}
    </span>
  );
}
