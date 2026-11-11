/**
 * Open Orders page — the user's pending or partially filled orders.
 *
 * Market-maker liquidity is deliberately excluded here: it belongs in the
 * order book, not in the list of orders the user can cancel.
 */
import { useAppDispatch, useAppSelector } from '../../../app/store/hooks';
import { selectOpenOrders, selectOrdersLoaded, cancelOrderThunk } from '../trading/tradingSlice';
import { addNotification } from '../../notifications/notificationsSlice';
import { PageHeader } from '../../../components/ui/PageHeader';
import { Card } from '../../../components/ui/Card';
import { LoadingSpinner } from '../../../components/ui/LoadingSpinner';
import { Table } from '../../../components/ui/table/Table.jsx';
import { TableHeader } from '../../../components/ui/table/TableHeader.jsx';
import { TableBody } from '../../../components/ui/table/TableBody.jsx';
import { TableRow } from '../../../components/ui/table/TableRow.jsx';
import { TableHead } from '../../../components/ui/table/TableHead.jsx';
import { TableCell } from '../../../components/ui/table/TableCell.jsx';
import { Badge } from '../../../components/ui/Badge';
import { formatCurrency } from '../../../utils/format/formatCurrency';
import { formatDateTime } from '../../../utils/format/formatDateTime';

export default function OpenOrders() {
    const dispatch = useAppDispatch();
    const openOrders = useAppSelector(selectOpenOrders);
    const loaded = useAppSelector(selectOrdersLoaded);

    const cancelOne = async (id) => {
        const result = await dispatch(cancelOrderThunk(id));
        if (!cancelOrderThunk.fulfilled.match(result)) {
            // oxlint-disable-next-line react/purity
            const now = Date.now();
            dispatch(addNotification({ id: `notif_${now}_${id}`, type: 'error', title: 'Cancel failed', message: result.error?.message || `Could not cancel ${id}.`, timestamp: now, read: false }));
        }
    };

    const handleCancelAll = async () => {
        for (const order of openOrders) await cancelOne(order.id);
    };

    return (<div className="space-y-6">
      <div className="flex flex-col sm:flex-row sm:items-end justify-between gap-4">
        <PageHeader title="Open Orders" description="Your active and partially filled orders resting in the book."/>

        {openOrders.length > 0 && (<button onClick={handleCancelAll} className="rounded-[10px] border border-[var(--bad)]/30 bg-[color-mix(in_srgb,var(--bad)_8%,transparent)] px-4 py-2.5 text-[13px] font-semibold text-[var(--bad)] transition-all hover:bg-[color-mix(in_srgb,var(--bad)_15%,transparent)] active:scale-[0.98]">
            Cancel All Orders
          </button>)}
      </div>

      <Card>
        {!loaded ? (<div className="flex justify-center py-12"><LoadingSpinner /></div>) : openOrders.length === 0 ? (<div className="flex flex-col items-center justify-center py-12 text-center">
            <div className="mb-4 flex h-16 w-16 items-center justify-center rounded-full bg-[var(--bg2)] text-2xl">📂</div>
            <h3 className="mb-2 font-display text-lg font-bold text-[var(--ink)]">No open orders</h3>
            <p className="text-sm text-[var(--mute)]">There are no pending or partially filled orders.</p>
          </div>) : (<div className="-mx-6 -mb-6">
            <Table>
              <TableHeader>
                <TableRow>
                  <TableHead className="px-6">Symbol</TableHead>
                  <TableHead>Type</TableHead>
                  <TableHead>Side</TableHead>
                  <TableHead align="right">Price</TableHead>
                  <TableHead align="right">Quantity</TableHead>
                  <TableHead align="right">Filled</TableHead>
                  <TableHead align="right">Placed</TableHead>
                  <TableHead align="center">Action</TableHead>
                </TableRow>
              </TableHeader>
              <TableBody>
                {openOrders.map((order) => (<TableRow key={order.id}>
                    <TableCell className="px-6 font-bold text-[var(--ink)]">{order.symbol}</TableCell>
                    <TableCell>
                      <span className="text-[12px] font-semibold uppercase tracking-wider text-[var(--mute)]">{order.type}</span>
                    </TableCell>
                    <TableCell>
                      <Badge variant={order.side === 'buy' ? 'positive' : 'negative'}>{order.side.toUpperCase()}</Badge>
                    </TableCell>
                    <TableCell align="right" mono className="text-[var(--ink)] font-semibold">
                      {order.type === 'limit' ? formatCurrency(order.price) : 'MKT'}
                    </TableCell>
                    <TableCell align="right" mono className="text-[var(--mute)]">{order.quantity.toLocaleString()}</TableCell>
                    <TableCell align="right" mono className="text-[var(--ink-faint)]">{order.filled.toLocaleString()}</TableCell>
                    <TableCell align="right" mono className="text-[var(--mute)]">{formatDateTime(order.placedAt)}</TableCell>
                    <TableCell align="center">
                      <button onClick={() => cancelOne(order.id)} className="rounded-lg border border-[var(--line)] px-3 py-1.5 text-[12px] font-semibold text-[var(--bad)] transition-colors hover:border-[var(--bad)] hover:bg-[color-mix(in_srgb,var(--bad)_8%,transparent)]">
                        Cancel
                      </button>
                    </TableCell>
                  </TableRow>))}
              </TableBody>
            </Table>
          </div>)}
      </Card>
    </div>);
}
