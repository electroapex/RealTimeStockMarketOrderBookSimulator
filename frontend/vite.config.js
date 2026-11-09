import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';
import tailwindcss from '@tailwindcss/vite';
/**
 * Vite configuration for the Stock Market frontend.
 *
 * The proxy section forwards /api/* requests to the Crow backend
 * during development so the frontend can use relative URLs without
 * hard-coding the backend port.
 */
export default defineConfig({
    plugins: [react(), tailwindcss()],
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
