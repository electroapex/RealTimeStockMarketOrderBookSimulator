/**
 * Portfolio slice — executed-activity summary from GET /api/portfolio.
 *
 * The backend has no user accounts, balances or positions (both sides of
 * every trade belong to the same simulated desk, so positions would always
 * net to zero). This slice therefore holds what the backend can truthfully
 * report: totals and a per-instrument breakdown of executed trades.
 */
import { createSlice, createAsyncThunk } from '@reduxjs/toolkit';
import { getPortfolio } from '../../api/portfolio/portfolio.api';

/** Load the activity summary. */
export const fetchPortfolio = createAsyncThunk('portfolio/fetchPortfolio', async () => {
    return await getPortfolio();
});

const portfolioSlice = createSlice({
    name: 'portfolio',
    initialState: { summary: null, instruments: [], note: '', isLoading: false, error: null },
    reducers: {},
    extraReducers: (builder) => {
        builder
            .addCase(fetchPortfolio.pending, (state) => {
                state.isLoading = true;
                state.error = null;
            })
            .addCase(fetchPortfolio.fulfilled, (state, action) => {
                state.isLoading = false;
                state.summary = action.payload.summary;
                state.instruments = action.payload.instruments;
                state.note = action.payload.note;
            })
            .addCase(fetchPortfolio.rejected, (state, action) => {
                state.isLoading = false;
                state.error = action.error.message;
            });
    },
});

export const portfolioReducer = portfolioSlice.reducer;

/** Totals across all instruments, or null before the first load. */
export const selectPortfolioSummary = (state) => state.portfolio.summary;

/** Per-instrument executed activity. */
export const selectPortfolioInstruments = (state) => state.portfolio.instruments;

export default portfolioSlice.reducer;
