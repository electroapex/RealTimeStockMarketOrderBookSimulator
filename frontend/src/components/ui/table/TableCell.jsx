/**
 * TableCell — single data cell.
 */
export function TableCell({ align = 'left', mono = false, className = '', children, ...rest }) {
    return (<td className={`whitespace-nowrap px-5 py-3 text-[var(--ink-soft)] ${align === 'right'
            ? 'text-right tabular-nums'
            : align === 'center'
                ? 'text-center'
                : 'text-left'} ${mono ? 'font-mono tabular-nums' : ''} ${className}`} {...rest}>
      {children}
    </td>);
}
