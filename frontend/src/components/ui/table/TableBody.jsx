/**
 * TableBody — row group separated by subtle hairlines.
 */
export function TableBody({ className = '', children, ...rest }) {
    return (<tbody className={`align-top ${className}`} {...rest}>
      {children}
    </tbody>);
}
