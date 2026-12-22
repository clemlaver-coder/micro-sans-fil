import { defineConfig } from 'vite';

// Comma-separated list of extra hostnames allowed by the dev/preview server.
// Set per process, so no environment-specific hostname lives in this file.
const allowedHosts = (process.env.PREVIEW_ALLOWED_HOSTS ?? '')
  .split(',')
  .map((host) => host.trim())
  .filter(Boolean);

export default defineConfig({
  base: './',
  server: { host: '0.0.0.0', port: 3002, allowedHosts },
  preview: { host: '0.0.0.0', port: 3002, allowedHosts },
  build: { target: 'es2022' },
});
