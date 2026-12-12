#!/usr/bin/env node
'use strict';

// Full web-chain smoke: server.js static page + /api proxy -> FastAPI -> C++.
const { spawn, spawnSync } = require('child_process');
const path = require('path');

const PORT = Number(process.env.NARUTO_WEB_PORT || 3105);
const BASE = `http://127.0.0.1:${PORT}`;
const SERVER = path.join(__dirname, 'server.js');

function delay(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

async function api(endpoint, options = {}) {
  const response = await fetch(`${BASE}/api${endpoint}`, {
    method: options.method || 'GET',
    headers: options.body === undefined ? undefined : { 'Content-Type': 'application/json' },
    body: options.body === undefined ? undefined : JSON.stringify(options.body),
  });
  const text = await response.text();
  const body = text ? JSON.parse(text) : null;
  if (!response.ok) throw new Error(`${endpoint}: ${body?.detail || response.statusText}`);
  return body;
}

async function waitForWeb(child) {
  for (let i = 0; i < 100; i += 1) {
    if (child.exitCode !== null) throw new Error(`server.js exited early: ${child.exitCode}`);
    try {
      const response = await fetch(`${BASE}/api/health`, { signal: AbortSignal.timeout(800) });
      if (response.ok) return;
    } catch {
      // not ready
    }
    await delay(300);
  }
  throw new Error('web server did not become ready');
}

async function main() {
  const child = spawn(process.execPath, [SERVER, '--no-open'], {
    cwd: __dirname,
    env: {
      ...process.env,
      NARUTO_NO_OPEN: '1',
      NARUTO_WEB_PORT: String(PORT),
    },
    stdio: ['ignore', 'pipe', 'pipe'],
    windowsHide: true,
  });
  let output = '';
  child.stdout.on('data', (chunk) => { output += chunk.toString(); });
  child.stderr.on('data', (chunk) => { output += chunk.toString(); });
  try {
    await waitForWeb(child);
    const root = await fetch(`${BASE}/`).then((response) => response.text());
    if (!root.includes('<title>火影忍者')) throw new Error('index.html was not served');
    const glossary = await api('/glossary');
    if (!Array.isArray(glossary.entries) || glossary.entries.length < 30) {
      throw new Error('glossary endpoint did not return the authoritative entries');
    }
    const directGlossary = await fetch('http://127.0.0.1:8000/api/glossary').then((response) => response.json());
    if (!Array.isArray(directGlossary.entries)) {
      throw new Error('FastAPI /api/glossary alias did not return entries');
    }
    const uiKeys = await api('/ui-keys');
    if (!uiKeys.labels?.SPEED || !uiKeys.attributes?.SPEED) {
      throw new Error('UI status/attribute mapping is incomplete');
    }

    const run = await api('/runs', {
      method: 'POST',
      body: { route: 'UZUMAKI', difficulty: 0, seed: 424242 },
    });
    if (!run.current_nodes?.length) throw new Error('run has no nodes');
    await api(`/runs/${run.run_id}/node`, {
      method: 'POST',
      body: { node_id: run.current_nodes[0].id },
    });
    const battle = await api(`/runs/${run.run_id}/battle`);
    if (!battle.enemy_ai?.intent_desc || !battle.enemy_ai?.passive_name) {
      throw new Error('enemy intent/passive transparency fields are missing');
    }
    if (!('last_enemy_action' in battle.enemy_ai)) {
      throw new Error('last_enemy_action field is missing');
    }
    const affordable = battle.hand.find((card) => card.cost <= battle.player.chakra);
    if (!affordable) throw new Error('no affordable opening card');
    const played = await api(`/runs/${run.run_id}/battle/play`, {
      method: 'POST',
      body: { card_id: affordable.id, target: 'ENEMY' },
    });
    if (!played.ok) throw new Error(`play failed: ${played.error}`);
    const ended = await api(`/runs/${run.run_id}/battle/end-turn`, {
      method: 'POST',
      body: {},
    });
    if (!ended.ok) throw new Error('end turn failed');

    // This is the same query the browser uses after a refresh.
    const runs = await api('/runs');
    if (!runs.some((entry) => entry.run_id === run.run_id)) {
      throw new Error('run list did not preserve the active run for refresh restore');
    }
    console.log(JSON.stringify({
      ok: true,
      static: true,
      proxy: true,
      run_id: run.run_id,
      enemy: battle.enemy.name,
      card: affordable.name,
      glossary_entries: glossary.entries.length,
      refresh_restore: true,
    }, null, 2));
  } catch (error) {
    console.error(`WEB SMOKE FAILED: ${error.stack || error.message || error}`);
    console.error(output.slice(-2500));
    process.exitCode = 1;
  } finally {
    if (process.platform === 'win32' && child.pid) {
      spawnSync('taskkill', ['/pid', String(child.pid), '/T', '/F'], { stdio: 'ignore' });
    } else {
      try { child.kill('SIGTERM'); } catch { /* noop */ }
    }
  }
}

main();
