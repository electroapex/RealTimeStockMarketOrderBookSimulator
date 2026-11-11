import { createSlice } from '@reduxjs/toolkit';

const portfolioAccountSlice = createSlice({
    name: 'portfolioAccount',
    initialState: {
        cashBalance: null,
        totalValue: null,
        totalUnrealizedPnl: 0,
        accountCurrency: 'USD',
        fxStale: false,
        holdings: [],
    },
    reducers: {
        setPortfolioAccount: (state, action) => {
            const d = action.payload || {};
            state.cashBalance = d.cashBalance ?? d.cash_balance ?? state.cashBalance;
            state.totalValue = d.totalValue ?? d.total_value ?? state.totalValue;
            state.totalUnrealizedPnl = d.totalUnrealizedPnl ?? d.total_unrealized_pnl ?? state.totalUnrealizedPnl;
            state.accountCurrency = d.accountCurrency ?? d.account_currency ?? state.accountCurrency;
            state.fxStale = d.fxStale ?? d.fx_stale ?? state.fxStale;
            if (Array.isArray(d.holdings)) state.holdings = d.holdings;
        },
    },
});

export const { setPortfolioAccount } = portfolioAccountSlice.actions;
export const portfolioAccountReducer = portfolioAccountSlice.reducer;

export const selectPortfolioAccount = (state) => state.portfolioAccount;

export default portfolioAccountSlice.reducer;
