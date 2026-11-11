/**
 * Positions Table — executed activity per instrument.
 *
 * The simulator has no accounts, so there are no holdings; each row is the
 * trade activity the backend has stored for one instrument.
 */
import { Table } from '../../../components/ui/table/Table.jsx';
import { TableHeader } from '../../../components/ui/table/TableHeader.jsx';
import { TableBody } from '../../../components/ui/table/TableBody.jsx';
import { TableRow } from '../../../components/ui/table/TableRow.jsx';
import { TableHead } from '../../../components/ui/table/TableHead.jsx';
import { TableCell } from '../../../components/ui/table/TableCell.jsx';
import { EmptyState } from '../../../components/ui/EmptyState';
import { formatCurrency } from '../../../utils/format/formatCurrency';

/** @param {{instruments: Array<{symbol: string, name?: string, tradeCount: number, volume: number, notional: number, vwap: number, lastTradePrice: number, marketPrice?: number}>}} props */
export function PositionsTable({ instruments }) {
    if (instruments.length === 0) {
        return (<EmptyState icon={<svg fill="none" viewBox="0 0 24 24" strokeWidth={1.5} stroke="currentColor">
            <path strokeLinecap="round" strokeLinejoin="round" d="M3 13.125C3 12.504 3.504 12 4.125 12h2.25c.621 0 1.125.504 1.125 1.125v6.75C7.5 20.496 6.996 21 6.375 21h-2.25A1.125 1.125 0 013 19.875v-6.75ZM9.75 8.625c0-.621.504-1.125 1.125-1.125h2.25c.621 0 1.125.504 1.125 1.125v11.25c0 .621-.504 1.125-1.125 1.125h-2.25a1.125 1.125 0 01-1.125-1.125V8.625ZM16.5 4.125c0-.621.504-1.125 1.125-1.125h2.25C20.496 3 21 3.504 21 4.125v15.75c0 .621-.504 1.125-1.125 1.125h-2.25a1.125 1.125 0 01-1.125-1.125V4.125z"/>
          </svg>} title="No executed activity" description="Trades appear here once orders have matched."/>);
    }
    return (<div className="-mx-5 -mb-5">
      <Table dense>
        <TableHeader>
          <TableRow>
            <TableHead className="px-5">Symbol</TableHead>
            <TableHead align="right" className="px-5">Trades</TableHead>
            <TableHead align="right" className="px-5">Shares traded</TableHead>
            <TableHead align="right" className="px-5">VWAP</TableHead>
            <TableHead align="right" className="px-5">Last trade</TableHead>
            <TableHead align="right" className="px-5">Notional</TableHead>
          </TableRow>
        </TableHeader>
        <TableBody>
          {instruments.map((h) => (<TableRow key={h.symbol}>
              <TableCell className="px-5">
                <span className="font-semibold text-[var(--ink)]">{h.symbol}</span>
                <span className="ml-2 hidden text-[11.5px] text-[var(--ink-faint)] sm:inline">{h.name}</span>
              </TableCell>
              <TableCell align="right" mono className="px-5">{h.tradeCount.toLocaleString()}</TableCell>
              <TableCell align="right" mono className="px-5">{h.volume.toLocaleString()}</TableCell>
              <TableCell align="right" mono className="px-5 text-[var(--mute)]">{formatCurrency(h.vwap)}</TableCell>
              <TableCell align="right" mono className="px-5 text-[var(--mute)]">{formatCurrency(h.lastTradePrice)}</TableCell>
              <TableCell align="right" mono className="px-5 text-[var(--ink)]">{formatCurrency(h.notional)}</TableCell>
            </TableRow>))}
        </TableBody>
      </Table>
    </div>);
}
