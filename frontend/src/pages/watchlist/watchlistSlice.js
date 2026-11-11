/**
 * Watchlist slice — manages user's watchlist of tracked instruments.
 *
 * Stored as an ordered array of symbols. The UI resolves symbols
 * to full stock objects via the market slice.
 */
import { createSlice } from '@reduxjs/toolkit';
const initialState = {
    symbols: ['AAPL', 'MSFT', 'GOOGL', 'NVDA', 'TSLA', 'AMZN', 'META', 'JPM'],
};
const watchlistSlice = createSlice({
    name: 'watchlist',
    initialState,
    reducers: {
        addToWatchlist: (state, action) => {
            if (!state.symbols.includes(action.payload)) {
                state.symbols.push(action.payload);
            }
        },
        removeFromWatchlist: (state, action) => {
            state.symbols = state.symbols.filter((s) => s !== action.payload);
        },
        reorderWatchlist: (state, action) => {
            const { from, to } = action.payload;
            const [removed] = state.symbols.splice(from, 1);
            state.symbols.splice(to, 0, removed);
        },
    },
});
export const { addToWatchlist, removeFromWatchlist, reorderWatchlist } = watchlistSlice.actions;
export const watchlistReducer = watchlistSlice.reducer;
/** Watchlist symbols. */
export const selectWatchlistSymbols = (state) => state.watchlist.symbols;
/** Watchlist count. */
export const selectWatchlistCount = (state) => state.watchlist.symbols.length;
/** Check if a symbol is in the watchlist. */
export const selectIsInWatchlist = (symbol) => (state) => state.watchlist.symbols.includes(symbol);

export default watchlistSlice.reducer;
