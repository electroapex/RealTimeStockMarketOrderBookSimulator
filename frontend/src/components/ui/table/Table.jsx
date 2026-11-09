/**
 * Table — clean data table container.
 */
export function Table({ dense = false, className = '', children, ...rest }) {
    return (<div className="w-full overflow-x-auto">
      <table className={`w-full border-collapse text-left ${dense ? 'text-[12.5px]' : 'text-[13px]'} ${className}`} {...rest}>
        {children}
      </table>
    </div>);
}
