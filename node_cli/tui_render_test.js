#!/usr/bin/env node
'use strict';

// Headless layout test: uses neo-blessed with in-memory streams, so it can run
// in CI/CTest without a real terminal or the FastAPI backend.
const { PassThrough } = require('stream');
const blessed = require('neo-blessed');
const { Tui } = require('./tui');

const input = new PassThrough();
input.isTTY = true;
input.setRawMode = () => {};
input.resume();
const output = new PassThrough();
output.isTTY = true;
output.columns = 140;
output.rows = 42;
output.getColorDepth = () => 8;
output.write = () => true;

const screen = blessed.screen({
  input,
  output,
  smartCSR: true,
  fullUnicode: true,
  forceUnicode: true,
  mouse: true,
});

const api = {
  card: (id) => ({ id, name: '测试卡牌', cost: 1, type: 'NINJUTSU', element: 'FIRE', tags: [] }),
  relic: (id) => ({ id, name: '测试秘宝' }),
};

const tui = new Tui(api, { stop: () => {} });
tui.screen = screen;
tui.buildChrome();
tui.bindKeys();
tui.bindMouse();

const run = {
  run_id: 'render-test',
  route: 'UZUMAKI',
  act: 1,
  layer: 2,
  hp: 80,
  max_hp: 100,
  ryo: 60,
  base_chakra: 3,
  difficulty: 2,
  chaos: false,
  deck: [{ card_id: 'B01', upgraded: false }],
  relics: ['R01'],
  scrolls: [],
  current_nodes: [{ id: 'A1L3N1', kind: 'COMBAT', label: '遭遇战', enemy_id: 'M1_01' }],
  map: [[{ kind: 'COMBAT' }], [{ kind: 'REST' }], [{ kind: 'BOSS' }]],
  upgraded_ids: [],
};

const battle = {
  turn: 2,
  player: {
    name: '鸣人', hp: 80, max_hp: 100, block: 4, chakra: 3, max_chakra: 10,
    speed: 10, clones: 2, clone_cap: 5, nature_energy: 20, bijuu_rage: 10,
    blindness: 0, statuses: {},
  },
  enemy: { name: '白', hp: 120, max_hp: 145, block: 0, dodge: 0.1, speed: 16, statuses: {} },
  enemy_ai: {
    kind: 'BOSS', intent: '千本齐射', stage: '冰镜', mirror_shield: 24,
    izanagi_left: 0, space: '', reflecting: false, intangible: false,
  },
  hand: [{ id: 'B01', name: '苦无突刺', cost: 1, type: 'TAIJUTSU', element: 'NONE', tags: [] }],
  scrolls: [],
  summons: [],
  log: ['DAMAGE test 6'],
};

try {
  tui.currentRun = run;
  tui.layoutBattle(run, battle);
  screen.render();
  const columns = tui.layoutTwoColumn('玩家', '地图', '节点');
  if (!columns.listHeight || !columns.listWidth) throw new Error('two-column layout invalid');
  tui.openHelp();
  screen.render();
  tui.closeModal();
  tui.openDeck();
  screen.render();
  tui.closeModal();
  console.log(JSON.stringify({ ok: true, width: columns.listWidth, height: columns.listHeight }));
  tui.destroyScreenOnly();
  process.exit(0);
} catch (error) {
  console.error(`TUI RENDER FAILED: ${error.stack || error}`);
  try { tui.destroyScreenOnly(); } catch { /* noop */ }
  process.exit(1);
}
