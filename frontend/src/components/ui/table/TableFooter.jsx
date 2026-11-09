/**
 * TableFooter — summary row group with a top separator.
 */
export function TableFooter({ className = '', children, ...rest }) {
    return (<tfoot className={`border-t border-[var(--line)] bg-[var(--bg2)] ${className}`} {...rest}>
      {children}
    </tfoot>);
}
