/**
 * Open Orders Table — compact list of working orders with a cancel action.
 */
import { Table } from '../../../components/ui/table/Table.jsx';
import { TableHeader } from '../../../components/ui/table/TableHeader.jsx';
import { TableBody } from '../../../components/ui/table/TableBody.jsx';
import { TableRow } from '../../../components/ui/table/TableRow.jsx';
import { TableHead } from '../../../components/ui/table/TableHead.jsx';
import { TableCell } from '../../../components/ui/table/TableCell.jsx';
import { Badge } from '../../../components/ui/Badge';
import { Button } from '../../../components/ui/Button';
import { EmptyState } from '../../../components/ui/EmptyState';
import { formatCurrency } from '../../../utils/format/formatCurrency';
import { formatDateTime } from '../../../utils/format/formatDateTime';

/**
 * @param {object} props
 * @param {Array} props.orders open or partially filled orders from the backend
 * @param {(id: string) => void} props.onCancelOrder
 */
export function OpenOrdersTable({ orders, onCancelOrder }) {
    if (orders.length === 0) {
        return (<EmptyState icon={<svg fill="none" viewBox="0 0 24 24" strokeWidth={1.5} stroke="currentColor">
            <path strokeLinecap="round" strokeLinejoin="round" d="M9 12h6m-6 4h3M9 8h1.5"/>
          </svg>} title="No open orders" description="Limit orders that do not match immediately rest here and can be cancelled."/>);
    }
    return (<div className="-mx-5 -mb-5">
      <Table dense>
        <TableHeader>
          <TableRow>
            <TableHead className="px-5">Symbol</TableHead>
            <TableHead className="px-5">Side</TableHead>
            <TableHead className="px-5">Type</TableHead>
            <TableHead align="right" className="px-5">Trigger</TableHead>
            <TableHead align="right" className="px-5">Price</TableHead>
            <TableHead className="px-5">TIF</TableHead>
            <TableHead align="right" className="px-5">Filled / Qty</TableHead>
            <TableHead align="right" className="px-5">Placed</TableHead>
            <TableHead align="right" className="px-5">Action</TableHead>
          </TableRow>
        </TableHeader>
        <TableBody>
          {orders.map((ord) => (<TableRow key={ord.id}>
              <TableCell className="px-5 font-semibold text-[var(--ink)]">{ord.symbol}</TableCell>
              <TableCell className="px-5">
                <Badge variant={ord.side === 'buy' ? 'positive' : 'negative'}>{ord.side.toUpperCase()}</Badge>
              </TableCell>
              <TableCell className="px-5 capitalize text-[var(--mute)]">
                {ord.type.replace('_', '-')}
                {ord.source === 'bot' && <Badge variant="neutral" className="ml-2">BOT</Badge>}
              </TableCell>
              <TableCell align="right" mono className="px-5">
                {ord.triggerPrice ? `${formatCurrency(ord.triggerPrice)}${ord.triggered ? ' ✓' : ' …'}` : '—'}
              </TableCell>
              <TableCell align="right" mono className="px-5">{ord.type === 'market' || ord.type === 'stop' ? '—' : formatCurrency(ord.price)}</TableCell>
              <TableCell className="px-5 text-[var(--mute)]">{ord.timeInForce || 'GTC'}</TableCell>
              <TableCell align="right" mono className="px-5">
                {ord.filled.toLocaleString()} / {ord.quantity.toLocaleString()}
              </TableCell>
              <TableCell align="right" mono className="px-5 text-[var(--mute)]">{formatDateTime(ord.placedAt)}</TableCell>
              <TableCell align="right" className="px-5">
                <Button variant="ghost" size="sm" onClick={() => onCancelOrder(ord.id)}>Cancel</Button>
              </TableCell>
            </TableRow>))}
        </TableBody>
      </Table>
    </div>);
}
