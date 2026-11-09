/**
 * TableRow — data row with a soft hover state.
 */
export function TableRow({ selected = false, className = '', children, ...rest }) {
    return (<tr className={`border-b border-[var(--line)] last:border-0 transition-colors group ${selected
            ? 'bg-[color-mix(in_srgb,var(--gold)_8%,transparent)]'
            : 'hover:bg-[var(--bg2)]'} ${className}`} {...rest}>
      {children}
    </tr>);
}
