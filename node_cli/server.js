#!/usr/bin/env node
'use strict';

/*
 * Local-only web front end:
 *   browser -> :3000 static SPA -> /api/* proxy -> :8000 FastAPI -> C++ CLI.
 *
 * No React/Webpack and no npm dependencies beyond the existing optional TUI
 * packages. The server is intentionally bound to 127.0.0.1.
 */

const http = require('http');
const fs = require('fs');
const path = require('path');
const { spawn } = require('child_process');
const { Backend } = require('./backend');

const PROJECT_ROOT = path.resolve(__dirname, '..');
const PUBLIC_DIR = path.join(__dirname, 'public');
const WEB_PORT = Number(process.env.NARUTO_WEB_PORT || 3000);
const API_PORT = 8000;
const NO_OPEN = process.env.NARUTO_NO_OPEN === '1' || process.argv.includes('--no-open');

const MIME = {
  '.html': 'text/html; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.svg': 'image/svg+xml',
  '.png': 'image/png',
  '.ico': 'image/x-icon',
};

let server = null;
let backend = null;
let shuttingDown = false;

function log(message) {
  process.stdout.write(`[web] ${message}\n`);
}

function openBrowser(url) {
  if (NO_OPEN) return;
  try {
    if (process.platform === 'win32') {
      spawn('cmd', ['/c', 'start', '', url], {
        detached: true,
        stdio: 'ignore',
        windowsHide: true,
      }).unref();
    } else if (process.platform === 'darwin') {
      spawn('open', [url], { detached: true, stdio: 'ignore' }).unref();
    } else {
      spawn('xdg-open', [url], { detached: true, stdio: 'ignore' }).unref();
    }
  } catch (error) {
    log(`无法自动打开浏览器，请手动访问 ${url}（${error.message}）`);
  }
}

function proxyApi(req, res) {
  const targetPath = req.url.replace(/^\/api/, '') || '/';
  const headers = { ...req.headers, host: `127.0.0.1:${API_PORT}` };
  delete headers['content-length'];
  const proxyReq = http.request(
    {
      hostname: '127.0.0.1',
      port: API_PORT,
      path: targetPath,
      method: req.method,
      headers,
      timeout: 15000,
    },
    (proxyRes) => {
      const responseHeaders = { ...proxyRes.headers, 'access-control-allow-origin': '*' };
      res.writeHead(proxyRes.statusCode || 502, responseHeaders);
      proxyRes.pipe(res);
    }
  );
  proxyReq.on('timeout', () => {
    proxyReq.destroy(new Error('FastAPI proxy timeout'));
  });
  proxyReq.on('error', (error) => {
    if (!res.headersSent) {
      res.writeHead(502, { 'Content-Type': 'application/json; charset=utf-8' });
    }
    res.end(JSON.stringify({ detail: `FastAPI proxy error: ${error.message}` }));
  });
  req.pipe(proxyReq);
}

function safeStaticPath(urlPath) {
  let decoded;
  try {
    decoded = decodeURIComponent(urlPath.split('?')[0]);
  } catch {
    return null;
  }
  const relative = decoded === '/' ? 'index.html' : decoded.replace(/^\/+/, '');
  const resolved = path.resolve(PUBLIC_DIR, relative);
  if (resolved !== PUBLIC_DIR && !resolved.startsWith(PUBLIC_DIR + path.sep)) {
    return null;
  }
  return resolved;
}

function serveStatic(req, res) {
  if (req.method !== 'GET' && req.method !== 'HEAD') {
    res.writeHead(405, { 'Content-Type': 'text/plain; charset=utf-8' });
    res.end('Method Not Allowed');
    return;
  }
  const file = safeStaticPath(req.url || '/');
  if (!file) {
    res.writeHead(403, { 'Content-Type': 'text/plain; charset=utf-8' });
    res.end('Forbidden');
    return;
  }
  fs.stat(file, (error, stat) => {
    if (error || !stat.isFile()) {
      res.writeHead(404, { 'Content-Type': 'text/plain; charset=utf-8' });
      res.end('Not Found');
      return;
    }
    const ext = path.extname(file).toLowerCase();
    res.writeHead(200, {
      'Content-Type': MIME[ext] || 'application/octet-stream',
      'Content-Length': stat.size,
      'Cache-Control': ext === '.html' || ext === '.js' || ext === '.css' ? 'no-store' : 'public, max-age=60',
    });
    if (req.method === 'HEAD') {
      res.end();
      return;
    }
    fs.createReadStream(file).pipe(res);
  });
}

function handle(req, res) {
  if ((req.url || '').startsWith('/api/') || req.url === '/api') {
    proxyApi(req, res);
    return;
  }
  serveStatic(req, res);
}

function shutdown(exitCode = 0) {
  if (shuttingDown) return;
  shuttingDown = true;
  log('正在关闭页面服务与后台进程...');
  try {
    if (server) {
      server.close();
      if (typeof server.closeAllConnections === 'function') server.closeAllConnections();
    }
  } catch {
    // best effort
  }
  if (backend) backend.stop();
  if (exitCode) process.exitCode = exitCode;
}

process.on('SIGINT', () => {
  shutdown(130);
  setTimeout(() => process.exit(130), 80);
});
process.on('SIGTERM', () => {
  shutdown(143);
  setTimeout(() => process.exit(143), 80);
});
process.on('SIGHUP', () => {
  shutdown(129);
  setTimeout(() => process.exit(129), 80);
});
process.on('SIGBREAK', () => {
  shutdown(130);
  setTimeout(() => process.exit(130), 80);
});
process.on('uncaughtException', (error) => {
  shutdown(1);
  console.error(`[web] 未捕获异常: ${error.stack || error.message || error}`);
  setTimeout(() => process.exit(1), 80);
});
process.on('unhandledRejection', (error) => {
  shutdown(1);
  console.error(`[web] 未处理 Promise: ${error && error.stack ? error.stack : error}`);
  setTimeout(() => process.exit(1), 80);
});
process.on('exit', () => {
  if (!shuttingDown) {
    try { if (server) server.close(); } catch { /* noop */ }
    if (backend) backend.stopSync();
  }
});

async function main() {
  backend = new Backend();
  await backend.start();
  server = http.createServer(handle);
  server.on('error', (error) => {
    console.error(`[web] 页面服务启动失败: ${error.message}`);
    shutdown(1);
    setTimeout(() => process.exit(1), 80);
  });
  server.listen(WEB_PORT, '127.0.0.1', () => {
    const url = `http://127.0.0.1:${WEB_PORT}`;
    log(`页面已启动: ${url}`);
    log(`API 代理: ${url}/api/* -> http://127.0.0.1:${API_PORT}`);
    log('关闭此终端（Ctrl+C）会同时清理由本进程启动的 Python 后端。');
    openBrowser(url);
  });
}

main().catch((error) => {
  console.error(`[web] 启动失败: ${error.stack || error.message || error}`);
  shutdown(1);
  setTimeout(() => process.exit(1), 80);
});
