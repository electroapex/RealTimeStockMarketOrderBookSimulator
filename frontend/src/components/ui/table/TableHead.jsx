/**
 * TableHead — single column header cell.
 */
export function TableHead({ sortable = false, active = false, direction, align = 'left', className = '', children, ...rest }) {
    const alignClass = align === 'right' ? 'text-right' : align === 'center' ? 'text-center' : 'text-left';
    return (<th className={`whitespace-nowrap px-5 py-3 text-[11px] font-bold uppercase tracking-wider text-[var(--gold2)] ${sortable ? 'cursor-pointer select-none hover:text-[var(--gold)]' : ''} ${alignClass} ${className}`} {...rest}>
      <span className={`inline-flex items-center gap-1 ${align === 'right' ? 'justify-end' : ''}`}>
        {children}
        {sortable && (<svg className={`h-3 w-3 ${active ? 'text-[var(--gold)]' : 'opacity-50'}`} fill="none" viewBox="0 0 24 24" strokeWidth={2} stroke="currentColor">
            <path strokeLinecap="round" strokeLinejoin="round" d={active
                ? direction === 'asc'
                    ? 'M4.5 15.75l7.5-7.5 7.5 7.5'
                    : 'm19.5 8.25-7.5 7.5-7.5-7.5'
                : 'M3 7.5l3-3 3 3M6 4.5v15m3-3 3 3 3-3M18 19.5v-15m3 3-3-3-3 3'}/>
          </svg>)}
      </span>
    </th>);
}
