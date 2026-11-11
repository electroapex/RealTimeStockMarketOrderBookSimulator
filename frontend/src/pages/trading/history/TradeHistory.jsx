/**
 * Trade History page — executed trades and the full order history, both
 * loaded from MySQL through the backend and kept current by WebSocket events.
 */
import { useAppSelector } from '../../../app/store/hooks';
import { selectAllOrders, selectOrdersLoaded } from '../trading/tradingSlice';
import { selectAllTrades, selectTradesLoaded } from '../trading/tradesSlice';
import { PageHeader } from '../../../components/ui/PageHeader';
import { Card } from '../../../components/ui/Card';
import { LoadingSpinner } from '../../../components/ui/LoadingSpinner';
import { EmptyState } from '../../../components/ui/EmptyState';
import { Table } from '../../../components/ui/table/Table.jsx';
import { TableHeader } from '../../../components/ui/table/TableHeader.jsx';
import { TableBody } from '../../../components/ui/table/TableBody.jsx';
import { TableRow } from '../../../components/ui/table/TableRow.jsx';
import { TableHead } from '../../../components/ui/table/TableHead.jsx';
import { TableCell } from '../../../components/ui/table/TableCell.jsx';
import { Badge } from '../../../components/ui/Badge';
import { Button } from '../../../components/ui/Button';
import { exportCsv } from '../../../utils/export/exportCsv';
import { exportPdf } from '../../../utils/export/exportPdf';
import { formatCurrency } from '../../../utils/format/formatCurrency';
import { formatDateTime } from '../../../utils/format/formatDateTime';

const statusVariant = { filled: 'positive', partially_filled: 'warning', pending: 'info', cancelled: 'neutral' };

export default function TradeHistory() {
    const orders = useAppSelector(selectAllOrders);
    const trades = useAppSelector(selectAllTrades);
    const ordersLoaded = useAppSelector(selectOrdersLoaded);
    const tradesLoaded = useAppSelector(selectTradesLoaded);

    return (<div className="space-y-6">
      <PageHeader title="Trade History" description="Executed trades and the order history stored in the database."/>

      <Card title="Executed trades" description="Execution time and price are those of the match, not of order placement" action={trades.length > 0 ? (<div className="flex gap-2"><Button variant="secondary" size="sm" onClick={() => exportCsv('trades.csv', [
          { header: 'trade_id', value: (t) => t.id }, { header: 'executed_at_utc', value: (t) => t.executedAt },
          { header: 'symbol', value: (t) => t.symbol }, { header: 'taker_side', value: (t) => t.takerSide },
          { header: 'price', value: (t) => t.price }, { header: 'quantity', value: (t) => t.quantity },
          { header: 'buyer_order', value: (t) => t.buyerOrderId }, { header: 'seller_order', value: (t) => t.sellerOrderId },
        ], trades)}>Export CSV</Button><Button variant="secondary" size="sm" onClick={() => exportPdf('Trades', [
          { header: 'trade_id', value: (t) => t.id }, { header: 'executed_at_utc', value: (t) => t.executedAt },
          { header: 'symbol', value: (t) => t.symbol }, { header: 'taker_side', value: (t) => t.takerSide },
          { header: 'price', value: (t) => t.price }, { header: 'quantity', value: (t) => t.quantity },
          { header: 'buyer_order', value: (t) => t.buyerOrderId }, { header: 'seller_order', value: (t) => t.sellerOrderId },
        ], trades)}>Export PDF</Button></div>) : undefined}>
        {!tradesLoaded ? (<div className="flex justify-center py-12"><LoadingSpinner /></div>) : trades.length === 0 ? (<EmptyState title="No trades yet" description="A trade appears here when a buy and a sell order match."/>) : (<div className="-mx-6 -mb-6">
            <Table>
              <TableHeader>
                <TableRow>
                  <TableHead className="px-6">Executed</TableHead>
                  <TableHead>Trade</TableHead>
                  <TableHead>Symbol</TableHead>
                  <TableHead>Taker</TableHead>
                  <TableHead align="right">Price</TableHead>
                  <TableHead align="right">Quantity</TableHead>
                  <TableHead align="right">Buy / Sell order</TableHead>
                </TableRow>
              </TableHeader>
              <TableBody>
                {trades.map((t) => (<TableRow key={t.id}>
                    <TableCell className="px-6 font-mono text-[12px] text-[var(--mute)]">{formatDateTime(t.executedAt)}</TableCell>
                    <TableCell className="font-mono text-[12px] text-[var(--mute)]">{t.id}</TableCell>
                    <TableCell className="font-bold text-[var(--ink)]">{t.symbol}</TableCell>
                    <TableCell>
                      <Badge variant={t.takerSide === 'buy' ? 'positive' : 'negative'}>{(t.takerSide || '').toUpperCase()}</Badge>
                    </TableCell>
                    <TableCell align="right" mono className="font-semibold text-[var(--ink)]">{formatCurrency(t.price)}</TableCell>
                    <TableCell align="right" mono className="text-[var(--mute)]">{t.quantity.toLocaleString()}</TableCell>
                    <TableCell align="right" className="font-mono text-[11px] text-[var(--ink-faint)]">{t.buyerOrderId} / {t.sellerOrderId}</TableCell>
                  </TableRow>))}
              </TableBody>
            </Table>
          </div>)}
      </Card>

      <Card title="Order history" description="Every order with its placement time, fill and status" action={orders.length > 0 ? (<div className="flex gap-2"><Button variant="secondary" size="sm" onClick={() => exportCsv('orders.csv', [
          { header: 'order_id', value: (o) => o.id }, { header: 'placed_at_utc', value: (o) => o.placedAt },
          { header: 'symbol', value: (o) => o.symbol }, { header: 'side', value: (o) => o.side },
          { header: 'type', value: (o) => o.type }, { header: 'time_in_force', value: (o) => o.timeInForce },
          { header: 'limit_price', value: (o) => o.price }, { header: 'trigger_price', value: (o) => o.triggerPrice },
          { header: 'quantity', value: (o) => o.quantity }, { header: 'filled', value: (o) => o.filled },
          { header: 'status', value: (o) => o.status }, { header: 'source', value: (o) => o.source },
        ], orders)}>Export CSV</Button><Button variant="secondary" size="sm" onClick={() => exportPdf('Orders', [
          { header: 'order_id', value: (o) => o.id }, { header: 'placed_at_utc', value: (o) => o.placedAt },
          { header: 'symbol', value: (o) => o.symbol }, { header: 'side', value: (o) => o.side },
          { header: 'type', value: (o) => o.type }, { header: 'time_in_force', value: (o) => o.timeInForce },
          { header: 'limit_price', value: (o) => o.price }, { header: 'trigger_price', value: (o) => o.triggerPrice },
          { header: 'quantity', value: (o) => o.quantity }, { header: 'filled', value: (o) => o.filled },
          { header: 'status', value: (o) => o.status }, { header: 'source', value: (o) => o.source },
        ], orders)}>Export PDF</Button></div>) : undefined}>
        {!ordersLoaded ? (<div className="flex justify-center py-12"><LoadingSpinner /></div>) : orders.length === 0 ? (<EmptyState title="No orders yet" description="Orders you place on the Trading page are listed here."/>) : (<div className="-mx-6 -mb-6">
            <Table>
              <TableHeader>
                <TableRow>
                  <TableHead className="px-6">Placed</TableHead>
                  <TableHead>Order</TableHead>
                  <TableHead>Symbol</TableHead>
                  <TableHead>Side</TableHead>
                  <TableHead align="right">Type</TableHead>
                  <TableHead align="right">Limit</TableHead>
                  <TableHead align="right">Avg fill</TableHead>
                  <TableHead align="right">Filled / Qty</TableHead>
                  <TableHead align="center">Status</TableHead>
                </TableRow>
              </TableHeader>
              <TableBody>
                {orders.map((o) => (<TableRow key={o.id}>
                    <TableCell className="px-6 font-mono text-[12px] text-[var(--mute)]">{formatDateTime(o.placedAt)}</TableCell>
                    <TableCell className="font-mono text-[12px] text-[var(--mute)]">{o.id}</TableCell>
                    <TableCell className="font-bold text-[var(--ink)]">{o.symbol}</TableCell>
                    <TableCell>
                      <Badge variant={o.side === 'buy' ? 'positive' : 'negative'}>{o.side.toUpperCase()}</Badge>
                    </TableCell>
                    <TableCell align="right">
                      <span className="text-[12px] font-semibold uppercase tracking-wider text-[var(--mute)]">{o.type.replace('_', '-')}{o.timeInForce && o.timeInForce !== 'GTC' ? ` · ${o.timeInForce}` : ''}{o.source === 'bot' ? ' · BOT' : ''}</span>
                    </TableCell>
                    <TableCell align="right" mono className="text-[var(--mute)]">{o.type === 'limit' || o.type === 'stop_limit' ? formatCurrency(o.price) : o.type === 'stop' ? `stop ${formatCurrency(o.triggerPrice)}` : 'MKT'}</TableCell>
                    <TableCell align="right" mono className="font-semibold text-[var(--ink)]">{o.filled > 0 ? formatCurrency(o.avgPrice) : '—'}</TableCell>
                    <TableCell align="right" mono className="text-[var(--mute)]">{o.filled.toLocaleString()} / {o.quantity.toLocaleString()}</TableCell>
                    <TableCell align="center">
                      <Badge variant={statusVariant[o.status] || 'neutral'}>{o.status.replace('_', ' ').toUpperCase()}</Badge>
                    </TableCell>
                  </TableRow>))}
              </TableBody>
            </Table>
          </div>)}
      </Card>
    </div>);
}
