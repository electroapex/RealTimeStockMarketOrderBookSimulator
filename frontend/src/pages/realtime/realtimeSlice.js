/**
 * Realtime slice — WebSocket connection state.
 *
 * `status` is "connecting" | "connected" | "disconnected"; `lastEventId`
 * is the id of the last applied server event (see socket.js).
 */
import { createSlice } from '@reduxjs/toolkit';
import { loadInitialData } from './loadInitialData';

const realtimeSlice = createSlice({
    name: 'realtime',
    initialState: {
        status: 'connecting',
        lastEventId: 0,
        lastEventType: null,
        lastSyncAt: null,
        /** 'loading' until the first REST snapshot succeeds, then 'done'; 'error' while it keeps failing. */
        initialLoad: 'loading',
        loadError: null,
    },
    reducers: {
        setConnectionStatus: (state, action) => {
            state.status = action.payload;
        },
        recordEvent: (state, action) => {
            state.lastEventId = action.payload.eventId;
            state.lastEventType = action.payload.type;
        },
        markSynced: (state) => {
            state.lastSyncAt = new Date().toISOString();
        },
    },
    extraReducers: (builder) => {
        builder
            .addCase(loadInitialData.fulfilled, (state) => {
                state.initialLoad = 'done';
                state.loadError = null;
            })
            .addCase(loadInitialData.rejected, (state, action) => {
                if (state.initialLoad !== 'done') state.initialLoad = 'error';
                state.loadError = action.error.message || 'Could not load data from the backend.';
            });
    },
});

export const { setConnectionStatus, recordEvent, markSynced } = realtimeSlice.actions;
export const realtimeReducer = realtimeSlice.reducer;

export default realtimeSlice.reducer;
