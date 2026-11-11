/**
 * Replay slice — historical replay state from the backend.
 *
 * The backend is authoritative for the virtual clock, state machine and
 * statistics. This slice only stores the latest ReplayStatus payload and
 * exposes thunks that call the replay REST endpoints; the response already
 * contains the updated status.
 */
import { createSlice, createAsyncThunk } from '@reduxjs/toolkit';
import {
    getReplayStatus,
    startReplay,
    pauseReplay,
    resumeReplay,
    stopReplay,
    restartReplay,
    setReplaySpeed,
    seekReplay,
} from '../../api/replay/replay.api';
import { applyStatus } from './replayUtils.js';

const initialState = {
    status: null,
    loading: false,
    error: null,
};

export const fetchReplayStatus = createAsyncThunk('replay/fetchStatus', async () => {
    const data = await getReplayStatus();
    return data?.data ?? data;
});

export const startReplayThunk = createAsyncThunk('replay/start', async () => {
    const data = await startReplay();
    return data?.data ?? data;
});
export const pauseReplayThunk = createAsyncThunk('replay/pause', async () => {
    const data = await pauseReplay();
    return data?.data ?? data;
});
export const resumeReplayThunk = createAsyncThunk('replay/resume', async () => {
    const data = await resumeReplay();
    return data?.data ?? data;
});
export const stopReplayThunk = createAsyncThunk('replay/stop', async () => {
    const data = await stopReplay();
    return data?.data ?? data;
});
export const restartReplayThunk = createAsyncThunk('replay/restart', async () => {
    const data = await restartReplay();
    return data?.data ?? data;
});
export const setReplaySpeedThunk = createAsyncThunk('replay/setSpeed', async (speed) => {
    const data = await setReplaySpeed(speed);
    return data?.data ?? data;
});
export const seekReplayThunk = createAsyncThunk('replay/seek', async (timestampMs) => {
    const data = await seekReplay(timestampMs);
    return data?.data ?? data;
});

const replaySlice = createSlice({
    name: 'replay',
    initialState,
    reducers: {
        setReplayStatus: (state, action) => {
            applyStatus(state, action.payload);
        },
    },
    extraReducers: (builder) => {
        const handlers = [
            fetchReplayStatus,
            startReplayThunk,
            pauseReplayThunk,
            resumeReplayThunk,
            stopReplayThunk,
            restartReplayThunk,
            setReplaySpeedThunk,
            seekReplayThunk,
        ];
        handlers.forEach((thunk) => {
            builder
                .addCase(thunk.pending, (state) => { state.loading = true; state.error = null; })
                .addCase(thunk.fulfilled, (state, action) => {
                    state.loading = false;
                    const payload = action.payload;
                    const status = payload?.status ?? payload;
                    if (status) applyStatus(state, status);
                })
                .addCase(thunk.rejected, (state, action) => {
                    state.loading = false;
                    state.error = action.error?.message || 'Replay request failed';
                });
        });
    },
});

export const { setReplayStatus } = replaySlice.actions;
export const replayReducer = replaySlice.reducer;

export const selectReplayStatus = (state) => state.replay.status;
export const selectReplayLoading = (state) => state.replay.loading;
export const selectReplayError = (state) => state.replay.error;

export default replaySlice.reducer;
