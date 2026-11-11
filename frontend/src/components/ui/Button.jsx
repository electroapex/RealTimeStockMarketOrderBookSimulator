/**
 * Button — primary action control.
 */
const VARIANT_CLASSES = {
  primary:
    "bg-[var(--gold)] text-[#1a1405] hover:bg-[var(--gold2)] hover:text-[#1a1405] active:scale-[0.98] focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[var(--gold)] shadow-md shadow-[var(--gold)]/20",
  secondary:
    "bg-[var(--card)] border border-[var(--line)] text-[var(--ink)] hover:border-[var(--gold)] hover:text-[var(--gold2)] active:scale-[0.98] focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[var(--gold)]",
  ghost:
    "text-[var(--mute)] hover:bg-[var(--bg2)] hover:text-[var(--ink)] active:scale-[0.98] focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[var(--gold)]",
  danger:
    "bg-[var(--bad)] text-white hover:brightness-110 active:scale-[0.98] shadow-md shadow-[var(--bad)]/20 focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[var(--bad)]",
  success:
    "bg-[var(--ok)] text-white hover:brightness-110 active:scale-[0.98] shadow-md shadow-[var(--ok)]/20 focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-[var(--ok)]",
};

const SIZE_CLASSES = {
  sm: "h-8 rounded-[10px] px-4 text-[12.5px] gap-1.5 font-medium",
  md: "h-10 rounded-[10px] px-5 text-[13px] gap-2 font-semibold",
  lg: "h-12 rounded-[10px] px-6 text-[14px] gap-2 font-bold",
};

export function Button({
  variant = "primary",
  size = "md",
  loading = false,
  icon,
  children,
  className = "",
  disabled,
  ...rest
}) {
  const isDisabled = disabled || loading;
  return (
    <button
      className={`inline-flex items-center justify-center whitespace-nowrap transition-all select-none focus-visible:outline-hidden disabled:pointer-events-none disabled:opacity-50 ${VARIANT_CLASSES[variant]} ${SIZE_CLASSES[size]} ${className}`}
      disabled={isDisabled}
      {...rest}
    >
      {loading ? (
        <svg
          className="h-4 w-4 shrink-0 animate-spin"
          viewBox="0 0 24 24"
          fill="none"
          aria-hidden="true"
        >
          <circle
            className="opacity-25"
            cx="12"
            cy="12"
            r="10"
            stroke="currentColor"
            strokeWidth="4"
          />
          <path
            className="opacity-75"
            fill="currentColor"
            d="M4 12a8 8 0 018-8V0C5.373 0 0 5.373 0 12h4z"
          />
        </svg>
      ) : (
        icon && <span className="shrink-0 [&>svg]:h-4 [&>svg]:w-4">{icon}</span>
      )}
      {children}
    </button>
  );
}
