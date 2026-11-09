/**
 * React entry point.
 *
 * Mounts the root App component into the DOM. StrictMode is enabled
 * to help catch common issues during development.
 */
import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import './styles/index.css';
import App from './app/App';
createRoot(document.getElementById('root')).render(<StrictMode>
    <App />
  </StrictMode>);
