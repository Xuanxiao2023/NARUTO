#!/usr/bin/env node
'use strict';

const chalk = require('chalk');
const { Backend } = require('./backend');
const { ApiClient } = require('./api');

let tui = null;
let shuttingDown = false;

function cleanup() {
  if (shuttingDown) return;
  shuttingDown = true;
  try {
    if (tui) tui.safeDestroy();
  } catch {
    // best effort
  }
}

process.on('exit', cleanup);
process.on('SIGINT', () => {
  cleanup();
  process.exit(130);
});
process.on('SIGTERM', () => {
  cleanup();
  process.exit(143);
});
process.on('SIGHUP', () => {
  cleanup();
  process.exit(129);
});
process.on('SIGBREAK', () => {
  cleanup();
  process.exit(130);
});
process.on('uncaughtException', (error) => {
  cleanup();
  // screen.destroy() has already released mouse capture in cleanup().
  console.error(chalk.red(`未捕获异常: ${error.stack || error.message || error}`));
  process.exit(1);
});
process.on('unhandledRejection', (error) => {
  cleanup();
  console.error(chalk.red(`未处理 Promise: ${error && error.stack ? error.stack : error}`));
  process.exit(1);
});

async function main() {
  const backend = new Backend();
  try {
    await backend.start();
    const api = new ApiClient();
    await api.loadCatalogs();
    const { Tui } = require('./tui');
    tui = new Tui(api, backend);
    await tui.start();
  } catch (error) {
    cleanup();
    backend.stop();
    console.error(chalk.red(`启动失败: ${error.message || error}`));
    process.exitCode = 1;
  } finally {
    if (tui) tui.safeDestroy();
    else backend.stop();
  }
}

if (process.argv.includes('--smoke-test')) {
  // Retains the original non-interactive end-to-end test entry point.
  require('./smoke_test');
} else {
  main();
}
