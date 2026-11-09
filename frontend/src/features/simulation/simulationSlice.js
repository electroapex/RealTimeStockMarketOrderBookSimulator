import { createSlice, createAsyncThunk } from '@reduxjs/toolkit';
import { api } from '../../services/api/client';

export const fetchSimulation = createAsyncThunk('simulation/fetch', () => api.getSimulationStatus());
export const startSimulationThunk = createAsyncThunk('simulation/start', (intervalMs) => api.startSimulation(intervalMs));
export const stopSimulationThunk = createAsyncThunk('simulation/stop', () => api.stopSimulation());

const simulationSlice = createSlice({
    name: 'simulation',
    initialState: { running: false, intervalMs: 800, ordersPlaced: 0, ordersFailed: 0, error: null },
    reducers: {
        /** Applied from the `simulation.status` WebSocket event. */
        simulationStatus: (state, action) => ({ ...state, ...action.payload, error: null }),
    },
    extraReducers: (builder) => {
        const apply = (state, action) => ({ ...state, ...action.payload, error: null });
        builder
            .addCase(fetchSimulation.fulfilled, apply)
            .addCase(startSimulationThunk.fulfilled, apply)
            .addCase(stopSimulationThunk.fulfilled, apply)
            .addCase(startSimulationThunk.rejected, (state, action) => { state.error = action.error.message; })
            .addCase(stopSimulationThunk.rejected, (state, action) => { state.error = action.error.message; })
            .addCase(fetchSimulation.rejected, (state, action) => { state.error = action.error.message; });
    },
});

export const { simulationStatus } = simulationSlice.actions;
export const simulationReducer = simulationSlice.reducer;
