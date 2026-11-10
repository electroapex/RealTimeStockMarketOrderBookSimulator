import { createLogger, defineConfig } from 'vite';
import react from '@vitejs/plugin-react';
import tailwindcss from '@tailwindcss/vite';

/**
 * Dev-server logger that hides proxy noise.
 *
 * When the backend restarts, or a tab is closed while the WebSocket is open,
 * Vite's proxy reports `ws proxy error`, `ws proxy socket error` or
 * `http proxy error` with a raw EPIPE/ECONNREFUSED stack. The frontend already
 * reconnects with back-off and shows a "Backend offline" badge, so those
 * stacks only bury real build errors.
 */
const logger = createLogger();
const logError = logger.error.bind(logger);
logger.error = (message, options) => {
    const text = String(message);
    if (text.includes('ws proxy error') || text.includes('ws proxy socket error') ||
        text.includes('http proxy error')) {
        return;
    }
    logError(message, options);
};

/**
 * Vite configuration for the Stock Market frontend.
 *
 * The proxy section forwards /api/* requests to the Crow backend
 * during development so the frontend can use relative URLs without
 * hard-coding the backend port.
 */
export default defineConfig({
    plugins: [react(), tailwindcss()],
    customLogger: logger,
    server: {
        proxy: {
            '/api': {
                target: 'http://localhost:8081',
                changeOrigin: true,
            },
            '/ws': {
                target: 'ws://localhost:8081',
                ws: true,
            },
        },
    },
});
