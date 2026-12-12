'use strict';

const { spawn, spawnSync } = require('child_process');
const fs = require('fs');
const path = require('path');

const PROJECT_ROOT = path.resolve(__dirname, '..');
const BUILD_DIR = path.join(PROJECT_ROOT, 'build');
const CLI_CANDIDATES = [
  path.join(BUILD_DIR, 'naruto_cli.exe'),
  path.join(BUILD_DIR, 'naruto_cli'),
  path.join(BUILD_DIR, 'Release', 'naruto_cli.exe'),
  path.join(BUILD_DIR, 'Debug', 'naruto_cli.exe'),
];
const BASE_URL = 'http://127.0.0.1:8000';

function log(message) {
  process.stdout.write(`[backend] ${message}\n`);
}

function findCli() {
  for (const candidate of CLI_CANDIDATES) {
    if (fs.existsSync(candidate)) return candidate;
  }
  return null;
}

function ensureNarutoCli() {
  if (findCli()) return findCli();
  log('未找到 naruto_cli.exe，尝试用 CMake 自动构建...');
  const cmake = process.env.CMAKE || 'cmake';
  const configure = spawnSync(
    cmake,
    [
      '-S', PROJECT_ROOT,
      '-B', BUILD_DIR,
      '-G', 'Ninja',
      '-DCMAKE_BUILD_TYPE=Release',
      '-DNARUTO_BUILD_PYTHON=OFF',
    ],
    { cwd: PROJECT_ROOT, stdio: 'inherit' }
  );
  if (configure.error || configure.status !== 0) {
    throw new Error(
      '自动 CMake 配置失败。请确认已安装 cmake + ninja，或在 Game/NARUTO/build 下先构建 naruto_cli.exe。'
    );
  }
  const build = spawnSync(
    cmake,
    ['--build', BUILD_DIR, '--config', 'Release', '--target', 'naruto_cli'],
    { cwd: PROJECT_ROOT, stdio: 'inherit' }
  );
  if (build.error || build.status !== 0) {
    throw new Error('自动构建 naruto_cli.exe 失败。');
  }
  const cli = findCli();
  if (!cli) throw new Error('构建完成后仍未找到 naruto_cli.exe。');
  return cli;
}

async function health(timeoutMs = 900) {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), timeoutMs);
  try {
    const response = await fetch(`${BASE_URL}/health`, { signal: controller.signal });
    if (!response.ok) return null;
    return await response.json();
  } catch {
    return null;
  } finally {
    clearTimeout(timer);
  }
}

async function waitForHealth(backend, timeoutMs = 30000) {
  const deadline = Date.now() + timeoutMs;
  while (Date.now() < deadline) {
    const result = await health();
    if (result) return result;
    if (backend.spawnError) {
      throw new Error(`无法启动 Python 后端：${backend.spawnError.message}`);
    }
    if (backend.child && backend.child.exitCode !== null) {
      throw new Error(
        `FastAPI 后端启动后立即退出（code=${backend.child.exitCode}）。\n${backend.stderrText.slice(-2000)}`
      );
    }
    await new Promise((resolve) => setTimeout(resolve, 500));
  }
  throw new Error('等待 FastAPI 后端启动超时（127.0.0.1:8000）。');
}

class Backend {
  constructor() {
    this.child = null;
    this.owned = false;
    this.stderrText = '';
    this.spawnError = null;
    this._exitHandler = () => this.stopSync();
    process.once('exit', this._exitHandler);
  }

  async start() {
    const existing = await health();
    if (existing) {
      log('检测到已有 FastAPI 后端，直接连接。');
      this.owned = false;
      return existing;
    }

    ensureNarutoCli();
    const python = process.env.NARUTO_PYTHON || 'python';
    const script = path.join(PROJECT_ROOT, 'python', 'campaign_manager.py');
    log(`启动后端：${python} ${script}`);
    this.child = spawn(python, [script], {
      cwd: PROJECT_ROOT,
      env: { ...process.env, PYTHONUNBUFFERED: '1' },
      stdio: ['ignore', 'ignore', 'pipe'],
      windowsHide: true,
    });
    this.owned = true;
    this.stderrText = '';
    this.spawnError = null;
    this.child.stderr.on('data', (chunk) => {
      this.stderrText += chunk.toString();
      if (this.stderrText.length > 8000) this.stderrText = this.stderrText.slice(-8000);
    });
    this.child.on('error', (error) => {
      this.spawnError = error;
      this.stderrText += `\nspawn error: ${error.message}`;
    });
    const result = await waitForHealth(this);
    log('FastAPI 已就绪。');
    return result;
  }

  stopSync() {
    if (!this.owned || !this.child) return;
    const pid = this.child.pid;
    this.owned = false;
    this.child = null;
    if (!pid) return;
    try {
      if (process.platform === 'win32') {
        spawnSync('taskkill', ['/pid', String(pid), '/T', '/F'], { stdio: 'ignore' });
      } else {
        process.kill(pid, 'SIGTERM');
      }
    } catch {
      // Process already gone.
    }
  }

  stop() {
    this.stopSync();
  }
}

module.exports = {
  BASE_URL,
  PROJECT_ROOT,
  Backend,
  ensureNarutoCli,
  health,
};
