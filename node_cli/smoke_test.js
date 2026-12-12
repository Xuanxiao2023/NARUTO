#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');

const { Backend, PROJECT_ROOT } = require('./backend');
const { ApiClient } = require('./api');

async function main() {
  const backend = new Backend();
  let passed = false;
  try {
    await backend.start();
    const api = new ApiClient();
    await api.loadCatalogs();
    const run = await api.createRun({
      route: 'UZUMAKI',
      difficulty: 0,
      seed: 20260307,
    });
    if (!run.current_nodes || run.current_nodes[0].kind !== 'COMBAT') {
      throw new Error('first node is not COMBAT');
    }
    await api.chooseNode(run.run_id, run.current_nodes[0].id);
    const battle = await api.getBattle(run.run_id);
    if (!battle.hand.length) throw new Error('opening hand is empty');
    const playable = battle.hand.find((card) => card.cost <= battle.player.chakra);
    if (!playable) throw new Error('no affordable card in opening hand');
    const played = await api.play(run.run_id, playable.id);
    if (!played.ok) throw new Error(`play failed: ${played.error || 'unknown'}`);
    const ended = await api.endTurn(run.run_id);
    if (!ended.ok) throw new Error('end turn failed');
    const state = await api.getRun(run.run_id);

    // Save/load endpoint check at a map boundary (separate fresh run).
    const mapRun = await api.createRun({ route: 'UCHIHA', difficulty: 0, seed: 20260308 });
    const save = await api.saveGame(mapRun.run_id, 'node-smoke');
    const saves = await api.listSaves();
    if (!saves.some((entry) => entry.slot === save.slot)) throw new Error('save list missing smoke save');
    const loaded = await api.loadGame(save.slot);
    if (loaded.run_id !== mapRun.run_id) throw new Error('loaded run id mismatch');

    console.log(JSON.stringify({
      ok: true,
      run_id: run.run_id,
      enemy: battle.enemy.name,
      card: playable.name,
      damage: played.damage,
      turn: ended.state ? ended.state.turn : null,
      battle_active: state.battle_active,
    }, null, 2));
    passed = true;
  } finally {
    try {
      fs.rmSync(path.join(PROJECT_ROOT, 'data', 'saves', 'node-smoke.json'), { force: true });
    } catch {
      // best-effort cleanup
    }
    backend.stop();
  }
  if (!passed) process.exitCode = 1;
}

main().catch((error) => {
  console.error(`SMOKE FAILED: ${error.stack || error.message || error}`);
  process.exitCode = 1;
});
