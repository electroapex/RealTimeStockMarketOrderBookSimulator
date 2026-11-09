/**
 * TableHeader — header row group with a subtle baseline separator.
 */
export function TableHeader({ className = '', children, ...rest }) {
    return (<thead className={`border-b border-[var(--line)] bg-[var(--bg2)] text-left ${className}`} {...rest}>
      {children}
    </thead>);
}
