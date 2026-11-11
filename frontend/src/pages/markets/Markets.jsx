/**
 * Markets — focused market discovery.
 *
 * Page context, search/filter, and a clean modern data table. Nothing
 * around the table competes with the data itself.
 */
import { useEffect, useMemo, useState } from 'react';
import { useNavigate, useSearchParams } from 'react-router-dom';
import { useAppDispatch, useAppSelector } from '../../app/store/hooks';
import { setSearchQuery, selectFilteredStocks, selectStockCount, selectMarketLoaded } from './marketSlice';
import { selectWatchlistSymbols, addToWatchlist, removeFromWatchlist } from '../watchlist/watchlistSlice';
import { Table } from '../../components/ui/table/Table.jsx';
import { TableHeader } from '../../components/ui/table/TableHeader.jsx';
import { TableBody } from '../../components/ui/table/TableBody.jsx';
import { TableRow } from '../../components/ui/table/TableRow.jsx';
import { TableHead } from '../../components/ui/table/TableHead.jsx';
import { TableCell } from '../../components/ui/table/TableCell.jsx';
import { Badge } from '../../components/ui/Badge';
import { Button } from '../../components/ui/Button';
import { PageHeader } from '../../components/ui/PageHeader';
import { EmptyState } from '../../components/ui/EmptyState';
import { Tabs } from '../../components/ui/Tabs';
import { LoadingSpinner } from '../../components/ui/LoadingSpinner';
import { formatCurrency } from '../../utils/format/formatCurrency';
import { formatCompact } from '../../utils/format/formatCompact';
import { formatPercent } from '../../utils/format/formatPercent';
export default function Markets() {
    const dispatch = useAppDispatch();
    const navigate = useNavigate();
    const [searchParams] = useSearchParams();
    const [activeSector, setActiveSector] = useState('all');
    const [sortField, setSortField] = useState('symbol');
    const [sortDir, setSortDir] = useState('asc');
    const [currentPage, setCurrentPage] = useState(1);
    const itemsPerPage = 10;
    const searchQuery = useAppSelector((state) => state.market.searchQuery);
    const filteredStocks = useAppSelector(selectFilteredStocks);
    const stockCount = useAppSelector(selectStockCount);
    const watchlistSymbols = useAppSelector(selectWatchlistSymbols);
    const marketLoaded = useAppSelector(selectMarketLoaded);
    useEffect(() => {
        const q = searchParams.get('q');
        if (q != null) {
            dispatch(setSearchQuery(q));
            setCurrentPage(1);
        }
    }, [searchParams, dispatch]);
    const displayStocks = useMemo(() => {
        let stocks = filteredStocks;
        if (activeSector !== 'all') {
            stocks = stocks.filter((s) => s.sector === activeSector);
        }
        return [...stocks].sort((a, b) => {
            const aVal = a[sortField];
            const bVal = b[sortField];
            // Instruments without a quote yet always sort last.
            if (aVal == null || bVal == null) return aVal == null ? (bVal == null ? 0 : 1) : -1;
            if (typeof aVal === 'string' && typeof bVal === 'string') {
                return sortDir === 'asc' ? aVal.localeCompare(bVal) : bVal.localeCompare(aVal);
            }
            return sortDir === 'asc' ? aVal - bVal : bVal - aVal;
        });
    }, [filteredStocks, activeSector, sortField, sortDir]);
    const totalPages = Math.ceil(displayStocks.length / itemsPerPage);
    const paginatedStocks = useMemo(() => {
        const start = (currentPage - 1) * itemsPerPage;
        return displayStocks.slice(start, start + itemsPerPage);
    }, [displayStocks, currentPage, itemsPerPage]);
    function handleSort(field) {
        if (sortField === field) {
            setSortDir((d) => (d === 'asc' ? 'desc' : 'asc'));
        }
        else {
            setSortField(field);
            setSortDir('asc');
        }
    }
    const columns = [
        { field: 'symbol', label: 'Symbol' },
        { field: 'name', label: 'Company', hideOn: 'sm' },
        { field: 'price', label: 'Price', align: 'right' },
        { field: 'changePercent', label: '% Change', align: 'right' },
        { field: 'volume', label: 'Volume', align: 'right', hideOn: 'md' },
    ];
    return (<div className="space-y-6">
      <PageHeader title="Markets" description="Discover and compare listed instruments."/>

      <div className="flex flex-col gap-3 lg:flex-row lg:items-center lg:justify-between">
        <Tabs value={activeSector} onChange={setActiveSector} tabs={[
            { value: 'all', label: 'All' },
            { value: 'Technology', label: 'Technology' },
            { value: 'Healthcare', label: 'Healthcare' },
            { value: 'Finance', label: 'Finance' },
            { value: 'Consumer', label: 'Consumer' },
        ]}/>
        <div className="flex items-center gap-3">
          <span className="text-[12px] font-medium text-[var(--mute)]">
            {displayStocks.length} of {stockCount} instruments
          </span>
          <div className="relative">
            <svg className="pointer-events-none absolute left-2.5 top-1/2 h-4 w-4 -translate-y-1/2 text-[var(--ink-faint)]" fill="none" viewBox="0 0 24 24" strokeWidth={2} stroke="currentColor">
              <path strokeLinecap="round" strokeLinejoin="round" d="m21 21-5.197-5.197m0 0A7.5 7.5 0 1 0 5.196 5.196a7.5 7.5 0 0 0 10.607 10.607Z"/>
            </svg>
            <input type="search" placeholder="Search symbol or company" value={searchQuery} onChange={(e) => {
            dispatch(setSearchQuery(e.target.value));
            setCurrentPage(1);
        }} aria-label="Search instruments" className="h-9 w-48 rounded-[10px] border border-[var(--line)] bg-[var(--bg2)] pl-9 pr-4 text-[13px] text-[var(--ink)] placeholder:text-[var(--ink-faint)] transition-all focus:w-64 focus:border-[var(--gold)] focus:outline-none focus:ring-[3px] focus:ring-[rgba(226,192,122,0.18)]"/>
          </div>
        </div>
      </div>

      <section className="rounded-2xl border border-[var(--line)] bg-[var(--card)] p-4 shadow-[var(--shadow)]">
        <div className="mb-3 flex items-center justify-between">
          <h3 className="text-[13px] font-bold tracking-widest uppercase text-[var(--ink-faint)]">Market heatmap</h3>
          <span className="text-[11.5px] text-[var(--mute)]">Size by volume · color by % change</span>
        </div>
        <div className="grid grid-cols-4 gap-2 sm:grid-cols-6 lg:grid-cols-8">
          {displayStocks.slice(0, 24).map((stock) => {
            const pct = stock.changePercent ?? 0;
            const intensity = Math.min(1, Math.abs(pct) / 5);
            const bg = pct >= 0
              ? `rgba(95, 212, 164, ${0.15 + intensity * 0.55})`
              : `rgba(255, 143, 122, ${0.15 + intensity * 0.55})`;
            return (
              <button key={stock.symbol} onClick={() => navigate(`/trading?symbol=${stock.symbol}`)}
                className="rounded-lg border border-[var(--line)] p-2 text-left transition-all hover:scale-[1.03] hover:border-[var(--gold)]"
                style={{ backgroundColor: bg }}>
                <div className="text-[12px] font-bold text-[var(--ink)]">{stock.symbol}</div>
                <div className={`font-mono text-[11px] font-semibold ${pct >= 0 ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>
                  {formatPercent(pct)}
                </div>
              </button>
            );
          })}
        </div>
      </section>

      <section className="overflow-hidden rounded-2xl border border-[var(--line)] bg-[var(--card)] shadow-[var(--shadow)]">
        <Table>
          <TableHeader>
            <TableRow>
              {columns.map((col) => (<TableHead key={col.field} sortable active={sortField === col.field} direction={sortDir} align={col.align} className={col.hideOn ? `hidden ${col.hideOn}:table-cell` : ''} onClick={() => handleSort(col.field)}>
                  {col.label}
                </TableHead>))}
              <TableHead className="hidden lg:table-cell">Sector</TableHead>
              <TableHead align="right" className="hidden sm:table-cell">
                Action
              </TableHead>
            </TableRow>
          </TableHeader>
          <TableBody>
            {paginatedStocks.map((stock) => {
            const isPositive = (stock.change ?? 0) >= 0;
            const sector = stock.sector;
            const isWatched = watchlistSymbols.includes(stock.symbol);
            const toggleWatchlist = (e) => {
                e.stopPropagation();
                if (isWatched) {
                    dispatch(removeFromWatchlist(stock.symbol));
                }
                else {
                    dispatch(addToWatchlist(stock.symbol));
                }
            };
            return (<TableRow key={stock.symbol} className="cursor-pointer" onClick={() => navigate(`/trading?symbol=${stock.symbol}`)}>
                  <TableCell>
                    <span className="font-bold text-[var(--ink)]">{stock.symbol}</span>
                  </TableCell>
                  <TableCell className={`hidden text-[var(--mute)] sm:table-cell`}>
                    {stock.name}
                  </TableCell>
                  <TableCell align="right" mono className="font-semibold text-[var(--ink)]">
                    {formatCurrency(stock.price)}
                  </TableCell>
                  <TableCell align="right">
                    <span className={`font-mono text-[12.5px] font-semibold tabular-nums ${isPositive ? 'text-[var(--ok)]' : 'text-[var(--bad)]'}`}>
                      {formatPercent(stock.changePercent)}
                    </span>
                  </TableCell>
                  <TableCell align="right" mono className={`hidden text-[var(--mute)] md:table-cell`}>
                    {formatCompact(stock.volume)}
                  </TableCell>
                  <TableCell className="hidden lg:table-cell">
                    {sector && <Badge variant="neutral">{sector}</Badge>}
                  </TableCell>
                  <TableCell align="right" className="hidden sm:table-cell">
                    <div className="flex items-center justify-end gap-2">
                      <button onClick={toggleWatchlist} className={`group flex h-8 w-8 items-center justify-center rounded-[10px] border border-[var(--line)] transition-all hover:border-[var(--gold)] ${isWatched ? 'text-[var(--gold)] bg-[var(--bg2)]' : 'text-[var(--ink-faint)] hover:text-[var(--gold)]'}`}>
                        <svg className="h-4 w-4 transition-transform group-hover:scale-110" fill={isWatched ? "currentColor" : "none"} viewBox="0 0 24 24" strokeWidth={1.5} stroke="currentColor">
                          <path strokeLinecap="round" strokeLinejoin="round" d="M11.48 3.499a.562.562 0 0 1 1.04 0l2.125 5.111a.563.563 0 0 0 .475.345l5.518.442c.499.04.701.663.321.988l-4.204 3.602a.563.563 0 0 0-.182.557l1.285 5.385a.562.562 0 0 1-.84.61l-4.725-2.885a.562.562 0 0 0-.586 0L6.982 20.54a.562.562 0 0 1-.84-.61l1.285-5.386a.562.562 0 0 0-.182-.557l-4.204-3.602a.562.562 0 0 1 .321-.988l5.518-.442a.563.563 0 0 0 .475-.345L11.48 3.5Z"/>
                        </svg>
                      </button>
                      <Button variant="secondary" size="sm" onClick={(e) => {
                    e.stopPropagation();
                    navigate(`/trading?symbol=${stock.symbol}`);
                }}>
                        Trade
                      </Button>
                    </div>
                  </TableCell>
                </TableRow>);
        })}
          </TableBody>
        </Table>

        {!marketLoaded && (<div className="flex justify-center py-12"><LoadingSpinner /></div>)}

        {marketLoaded && displayStocks.length === 0 && (<EmptyState icon={<svg fill="none" viewBox="0 0 24 24" strokeWidth={1.5} stroke="currentColor">
                <path strokeLinecap="round" strokeLinejoin="round" d="m21 21-5.197-5.197m0 0A7.5 7.5 0 1 0 5.196 5.196a7.5 7.5 0 0 0 10.607 10.607Z"/>
              </svg>} title="No instruments found" description={`Nothing matches "${searchQuery}"${activeSector !== 'all' ? ` in ${activeSector}` : ''}. Try another search.`}/>)}

        {totalPages > 1 && (<div className="flex items-center justify-between border-t border-[var(--line)] bg-[var(--bg2)] px-6 py-4">
            <span className="text-[13px] font-medium text-[var(--mute)]">
              Showing <span className="font-bold text-[var(--ink)]">{(currentPage - 1) * itemsPerPage + 1}</span> to <span className="font-bold text-[var(--ink)]">{Math.min(currentPage * itemsPerPage, displayStocks.length)}</span> of <span className="font-bold text-[var(--ink)]">{displayStocks.length}</span> results
            </span>
            <div className="flex gap-2">
              <button onClick={() => setCurrentPage(p => Math.max(1, p - 1))} disabled={currentPage === 1} className="rounded-[10px] border border-[var(--line)] bg-[var(--card)] px-4 py-2 text-[13px] font-semibold text-[var(--ink)] transition-all hover:border-[var(--gold)] hover:text-[var(--gold)] disabled:opacity-50 disabled:hover:border-[var(--line)] disabled:hover:text-[var(--ink)]">
                Previous
              </button>
              <button onClick={() => setCurrentPage(p => Math.min(totalPages, p + 1))} disabled={currentPage === totalPages} className="rounded-[10px] border border-[var(--line)] bg-[var(--card)] px-4 py-2 text-[13px] font-semibold text-[var(--ink)] transition-all hover:border-[var(--gold)] hover:text-[var(--gold)] disabled:opacity-50 disabled:hover:border-[var(--line)] disabled:hover:text-[var(--ink)]">
                Next
              </button>
            </div>
          </div>)}
      </section>
    </div>);
}
