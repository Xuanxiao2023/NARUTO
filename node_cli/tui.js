'use strict';

/*
 * Full-screen terminal UI built on neo-blessed.
 *
 * Layout:
 *   header (3 rows) + main content + footer (1 row)
 *   battle: 26% left / 48% center / 26% right
 *   map and non-combat screens: 30% left / 70% right
 *
 * Mouse:
 *   1 click selects a row, 2 clicks activate it.
 *   Action buttons activate immediately.
 * Keyboard:
 *   arrows / W/S move, Enter activates, 1-9 activate by row,
 *   Tab cycles panel focus, E ends turn, S scroll modal, D deck, ? help, Q quit.
 */

const blessed = require('neo-blessed');

const ROUTE_LABEL = {
  UZUMAKI: '漩涡一族',
  UCHIHA: '宇智波一族',
  CHAOS: '六道混血',
};

const NODE_LABEL = {
  COMBAT: '遭遇战',
  ELITE: '强敌突袭',
  REST: '休息营地',
  SHOP: '黑市 / 一乐拉面',
  EVENT: '忍界奇遇',
  BOSS: '章节宿命决战',
};

const NODE_MARK = {
  COMBAT: '[战]',
  ELITE: '[精]',
  REST: '[营]',
  SHOP: '[店]',
  EVENT: '[遇]',
  BOSS: '[王]',
};

const STATUS_LABEL = {
  BURN: '灼烧',
  AMATERASU: '黑炎',
  BLEED: '流血',
  POISON: '中毒',
  PARALYZE: '麻痹',
  STUN: '眩晕',
  ROOT: '定身',
  SEAL: '封印',
  WEAKEN: '虚弱',
  CONFUSE: '混乱',
  VULNERABLE: '易伤',
  BLINDNESS: '失明',
  CHARGE: '蓄力',
  DODGE: '闪避',
  SAGE_MODE: '仙人模式',
  KCM: '九尾查克拉',
  SIX_PATHS: '六道',
  MANGEKYO: '万花筒',
  ETERNAL_MANGEKYO: '永恒万花筒',
  SUSANOO: '须佐能乎',
  FULL_SUSANOO: '完全体须佐',
  RINNEGAN: '轮回眼',
  CHAKRA_LOCK: '查克拉锁',
  CARD_COST_UP: '手牌加费',
  FROST: '冻伤',
  SPORE: '孢子',
  BOMB: '粘土炸弹',
  DECAY: '腐朽',
  LAVA_SPACE: '熔岩空间',
  ICE_SPACE: '冰雪空间',
  GRAVITY_SPACE: '超重力空间',
  REFLECT: '反射',
  INTANGIBLE: '虚化',
  CONTROL_IMMUNITY: '霸体',
  SHARINGAN: '写轮眼',
  CURSE: '咒印',
  OPEN_GATE: '开门',
  HEAL_PER_TURN: '每回合回复',
  CHAKRA_PER_TURN: '每回合查克拉',
  BLOCK_PER_TURN: '每回合护甲',
  FIRST_BIG_HIT_HALVE: '首次重击减半',
  CHEAT_DEATH: '锁血',
  CLONE_VOLLEY_BONUS: '分身齐射强化',
  TOOL_FLAT: '忍具加伤',
  TAIJUTSU_FLAT: '体术加伤',
  NINJUTSU_FLAT: '忍术加伤',
  ALL_DAMAGE_FLAT: '全伤加成',
  PARALYZE_DAMAGE: '麻痹增伤',
  BURN_BONUS: '灼烧强化',
  SEAL_HEAL: '封印回复',
  DODGE_COUNTER: '闪避反击',
  BLINDNESS_RECOVERY: '失明恢复',
  LOW_HP_CHAKRA: '残血查克拉',
  LOW_HP_DAMAGE: '残血增伤',
  ULTIMATE_DISCOUNT: '终极减费',
  SCROLL_CD_REDUCTION: '秘卷冷却缩减',
  POISON_IMMUNE: '毒免疫',
  SUMMON_DURATION_BONUS: '通灵延时',
  METEOR: '天碍震星',
  RINNEGAN_SHADOW: '轮墓影子',
};

const TYPE_LABEL = {
  TAIJUTSU: '体术',
  NINJUTSU: '忍术',
  GENJUTSU: '幻术',
  TOOL: '忍具',
  FORM: '形态',
  SUMMON: '通灵',
  SCROLL: '秘卷',
};

const ELEMENT_LABEL = {
  NONE: '无',
  FIRE: '火',
  WIND: '风',
  LIGHTNING: '雷',
  EARTH: '土',
  WATER: '水',
  YIN: '阴',
  YANG: '阳',
  NATURE: '自然',
  BIJUU: '尾兽',
  SPACE_TIME: '时空',
  SIX_PATHS: '六道',
  GRAVITY: '引力',
  REPULSION: '斥力',
};

function stripTags(value) {
  return String(value).replace(/\{[^}]*\}/g, '');
}

function charWidth(ch) {
  const code = ch.codePointAt(0);
  if (code === 0x200d || (code >= 0x300 && code <= 0x36f)) return 0;
  return (code >= 0x1100 && code <= 0x115f) ||
    (code >= 0x2e80 && code <= 0xa4cf) ||
    (code >= 0xac00 && code <= 0xd7a3) ||
    (code >= 0xf900 && code <= 0xfaff) ||
    (code >= 0xfe10 && code <= 0xfe19) ||
    (code >= 0xfe30 && code <= 0xfe6f) ||
    (code >= 0xff00 && code <= 0xff60) ||
    (code >= 0xffe0 && code <= 0xffe6) ||
    (code >= 0x1f300 && code <= 0x1faff)
    ? 2
    : 1;
}

function displayWidth(value) {
  return Array.from(stripTags(value)).reduce((sum, ch) => sum + charWidth(ch), 0);
}

function padDisplay(value, width) {
  const current = displayWidth(value);
  return current >= width ? value : value + ' '.repeat(width - current);
}

function fitDisplay(value, width) {
  const plain = stripTags(value);
  if (displayWidth(plain) <= width) return padDisplay(value, width);
  let result = '';
  let used = 0;
  for (const ch of Array.from(plain)) {
    const size = charWidth(ch);
    if (used + size > width - 1) break;
    result += ch;
    used += size;
  }
  return result + '…';
}

function hpBar(current, max, width = 14) {
  if (max <= 0) max = 1;
  const ratio = Math.max(0, Math.min(1, current / max));
  const filled = Math.round(ratio * width);
  const bar = '#'.repeat(filled) + '.'.repeat(Math.max(0, width - filled));
  const tag = ratio > 0.55 ? 'green-fg' : ratio > 0.25 ? 'yellow-fg' : 'red-fg';
  return `{${tag}}${bar}{/} ${current}/${max}`;
}

function statusText(statuses) {
  if (!statuses) return '{gray-fg}无{/}';
  const parts = [];
  for (const [key, value] of Object.entries(statuses)) {
    if (!value || !value.stacks) continue;
    let line = `${STATUS_LABEL[key] || key} x${value.stacks}`;
    if (value.duration > 0) line += `(${value.duration})`;
    parts.push(value.debuff ? `{magenta-fg}${line}{/}` : `{green-fg}${line}{/}`);
  }
  return parts.length ? parts.join(' ') : '{gray-fg}无{/}';
}

function logLine(entry) {
  if (/DAMAGE|SHADOW_CLONE_VOLLEY/.test(entry)) return `{red-fg}${entry}{/}`;
  if (/HEAL|REVIVE|CHEAT_DEATH/.test(entry)) return `{green-fg}${entry}{/}`;
  if (/BLOCK|ICE_MIRRORS/.test(entry)) return `{cyan-fg}${entry}{/}`;
  if (/DODGE|INTANGIBLE|REFLECT/.test(entry)) return `{yellow-fg}${entry}{/}`;
  if (/CARD_PLAY|SUMMON|STATUS/.test(entry)) return `{white-fg}${entry}{/}`;
  return `{gray-fg}${entry}{/}`;
}

function clamp(value, min, max) {
  return Math.max(min, Math.min(max, value));
}

class ListPanel {
  constructor(tui, options) {
    this.tui = tui;
    this.items = options.items || [];
    this.selected = 0;
    this.offset = 0;
    this.top = options.top;
    this.left = options.left;
    this.width = options.width;
    this.height = options.height;
    this.title = options.title || '';
    this.onActivate = options.onActivate || (() => {});
    this.onSelect = options.onSelect || (() => {});
    this.box = blessed.box({
      parent: tui.screen,
      top: this.top,
      left: this.left,
      width: this.width,
      height: this.height,
      border: { type: 'line' },
      label: ` ${this.title} `,
      tags: true,
      mouse: true,
      keys: true,
      scrollable: false,
      padding: { left: 1, right: 1 },
      style: {
        border: { fg: 'gray' },
        fg: 'white',
        bg: 'black',
      },
    });
    this.tui.contentBoxes.push(this.box);
    this.tui.lists.push(this);
    this.tui.activeList = this;
    this.tui.focusList = this;
    this.render();
  }

  visibleRows() {
    return Math.max(1, this.height - 2);
  }

  ensureVisible() {
    const visible = this.visibleRows();
    if (this.selected < this.offset) this.offset = this.selected;
    if (this.selected >= this.offset + visible) this.offset = this.selected - visible + 1;
    this.offset = clamp(this.offset, 0, Math.max(0, this.items.length - visible));
  }

  render() {
    this.ensureVisible();
    const visible = this.visibleRows();
    const slice = this.items.slice(this.offset, this.offset + visible);
    const lines = slice.map((item, index) => {
      const actual = this.offset + index;
      const marker = actual === this.selected ? '{cyan-fg}>{/}' : ' ';
      const number = actual < 9 ? `[${actual + 1}]` : '[ ]';
      const label = item.label || String(item.value || '');
      const disabled = item.disabled ? '{gray-fg}' : '';
      const close = item.disabled ? '{/}' : '';
      return `${marker}${disabled} ${number} ${fitDisplay(label, this.width - 8)}${close}`;
    });
    if (!lines.length) lines.push('{gray-fg}（空）{/}');
    this.box.setContent(lines.join('\n'));
    this.box.style.border.fg = this.tui.focusList === this && !this.tui.modal ? 'cyan' : 'gray';
  }

  select(index) {
    if (!this.items.length) return;
    this.selected = clamp(index, 0, this.items.length - 1);
    this.ensureVisible();
    this.render();
    this.onSelect(this.items[this.selected], this.selected);
    this.tui.screen.render();
  }

  move(delta) {
    if (!this.items.length) return;
    this.select(this.selected + delta);
  }

  activate() {
    const item = this.items[this.selected];
    if (!item || item.disabled) return;
    this.onActivate(item, this.selected);
  }

  handleClick(row) {
    const index = this.offset + row;
    if (index < 0 || index >= this.items.length) return false;
    const now = Date.now();
    const last = this.tui.lastClick;
    const isDouble = last && last.list === this && last.index === index && now - last.time < 420;
    this.tui.lastClick = { list: this, index, time: now };
    this.select(index);
    if (isDouble) this.activate();
    return true;
  }

  handleWheel(delta) {
    const visible = this.visibleRows();
    this.offset = clamp(this.offset + delta, 0, Math.max(0, this.items.length - visible));
    this.render();
    this.tui.screen.render();
  }
}

class Tui {
  constructor(api, backend) {
    this.api = api;
    this.backend = backend;
    this.screen = null;
    this.headerInfo = null;
    this.headerButtons = [];
    this.footer = null;
    this.contentBoxes = [];
    this.lists = [];
    this.buttons = [];
    this.activeList = null;
    this.focusList = null;
    this.focusBox = null;
    this.focusTargets = [];
    this.pending = null;
    this.modal = null;
    this.modalBoxes = [];
    this.modalResolve = null;
    this.lastClick = null;
    this.closed = false;
    this.currentRun = null;
    this.currentBattle = null;
    this.helpText = null;
  }

  async start() {
    this.screen = blessed.screen({
      smartCSR: true,
      fullUnicode: true,
      forceUnicode: true,
      mouse: true,
      title: 'NARUTO · 忍界轮回',
      dockBorders: false,
      autoPadding: true,
    });
    if (this.screen.program && typeof this.screen.program.setMouse === 'function') {
      this.screen.program.setMouse({ enabled: true });
    }
    this.buildChrome();
    this.bindKeys();
    this.bindMouse();
    try {
      await this.mainMenu();
    } finally {
      this.safeDestroy();
    }
  }

  destroyScreenOnly() {
    if (!this.screen) return;
    try {
      if (this.screen.program && typeof this.screen.program.disableMouse === 'function') {
        this.screen.program.disableMouse();
      }
    } catch {
      // ignore terminal teardown races
    }
    try {
      this.screen.destroy();
    } catch {
      // terminal may already be gone
    }
    this.screen = null;
  }

  safeDestroy() {
    if (this.closed) return;
    this.closed = true;
    this.destroyScreenOnly();
    if (this.backend) this.backend.stop();
  }

  requestQuit() {
    this.closeModal();
    if (this.pending) {
      const pending = this.pending;
      this.pending = null;
      pending.resolve({ type: 'quit' });
    }
    this.safeDestroy();
  }

  buildChrome() {
    const width = this.screen.width;
    this.headerInfo = blessed.box({
      parent: this.screen,
      top: 0,
      left: 0,
      width: width,
      height: 3,
      tags: true,
      style: { fg: 'white', bg: 'black' },
      content: '',
    });
    this.footer = blessed.box({
      parent: this.screen,
      bottom: 0,
      left: 0,
      width: '100%',
      height: 1,
      tags: true,
      style: { fg: 'gray', bg: 'black' },
      content: '',
    });
    const buttonWidth = 11;
    const gap = 1;
    const total = buttonWidth * 3 + gap * 2;
    const start = Math.max(20, width - total - 1);
    this.headerButtons = [
      this.makeHeaderButton(start, 1, buttonWidth, '[帮助(?)]', () => this.openHelp()),
      this.makeHeaderButton(start + buttonWidth + gap, 1, buttonWidth, '[卡组(D)]', () => this.openDeck()),
      this.makeHeaderButton(start + (buttonWidth + gap) * 2, 1, buttonWidth, '[退出(Q)]', () => this.requestQuit()),
    ];
    this.updateHeader();
    this.setFooter('↑/↓ 选择   Enter 确认   鼠标单击选中、双击执行   ? 帮助   Q 退出');
  }

  makeHeaderButton(left, top, width, label, action) {
    const box = blessed.box({
      parent: this.screen,
      top,
      left,
      width,
      height: 1,
      tags: true,
      mouse: true,
      content: label,
      style: { fg: 'black', bg: 'cyan' },
    });
    const rect = { left, top, width, height: 1, action, header: true };
    this.buttons.push(rect);
    return box;
  }

  updateHeader() {
    if (!this.headerInfo || !this.screen) return;
    const width = this.screen.width;
    const run = this.currentRun;
    const battle = this.currentBattle;
    const title = '{cyan-fg}{bold}火影忍者 · 忍界轮回{/}';
    let info;
    if (!run) {
      info = '{gray-fg}选择宗族与难度，开始一段新的忍界轮回。{/}';
    } else {
      const turn = battle ? `回合 ${battle.turn}` : `第 ${run.layer + 1}/12 层`;
      info = `第 ${run.act} 章  ${turn}   {yellow-fg}金币 ${run.ryo}{/}   ` +
        `难度 {magenta-fg}Lv.${run.difficulty}{/}   ` +
        `${run.chaos ? '{cyan-fg}CHAOS{/}' : ''}   ${ROUTE_LABEL[run.route] || run.route}`;
    }
    this.headerInfo.setContent(`${title}  ${fitDisplay(info, Math.max(10, width - 38))}`);
    this.screen.render();
  }

  setFooter(text) {
    if (this.footer) {
      this.footer.setContent(fitDisplay(text, this.screen.width));
      this.screen.render();
    }
  }

  clearContent() {
    this.closeModal();
    for (const box of this.contentBoxes) {
      try { box.destroy(); } catch { /* noop */ }
    }
    this.contentBoxes = [];
    this.lists = [];
    this.buttons = this.buttons.filter((button) => button.header);
    this.activeList = null;
    this.focusList = null;
    this.focusBox = null;
    this.focusTargets = [];
  }

  addBox(options) {
    const box = blessed.box({
      parent: this.screen,
      top: options.top,
      left: options.left,
      width: options.width,
      height: options.height,
      border: options.border === false ? undefined : { type: 'line' },
      label: options.label ? ` ${options.label} ` : undefined,
      tags: true,
      mouse: options.mouse !== false,
      keys: options.keys !== false,
      scrollable: Boolean(options.scrollable),
      alwaysScroll: Boolean(options.scrollable),
      padding: options.padding || { left: 1, right: 1 },
      style: {
        border: { fg: options.borderColor || 'gray' },
        fg: options.fg || 'white',
        bg: options.bg || 'black',
      },
      content: options.content || '',
    });
    this.contentBoxes.push(box);
    return box;
  }

  makeButton(rect, label, action, style = {}) {
    const box = blessed.box({
      parent: this.screen,
      top: rect.top,
      left: rect.left,
      width: rect.width,
      height: rect.height || 1,
      tags: true,
      mouse: true,
      content: label,
      style: { fg: style.fg || 'black', bg: style.bg || 'cyan' },
    });
    this.contentBoxes.push(box);
    this.buttons.push({
      left: rect.left,
      top: rect.top,
      width: rect.width,
      height: rect.height || 1,
      action,
    });
    return box;
  }

  layoutBattle(run, battle) {
    this.clearContent();
    this.currentRun = run;
    this.currentBattle = battle;
    this.updateHeader();
    const W = this.screen.width;
    const H = this.screen.height;
    const mainTop = 3;
    const mainH = Math.max(12, H - 4);
    const leftW = Math.max(24, Math.floor(W * 0.26));
    const rightW = Math.max(24, Math.floor(W * 0.26));
    const centerW = Math.max(32, W - leftW - rightW);
    const left = this.addBox({ top: mainTop, left: 0, width: leftW, height: mainH, label: '我方', scrollable: true });
    const right = this.addBox({
      top: mainTop,
      left: leftW + centerW,
      width: rightW,
      height: mainH,
      label: '敌方',
      scrollable: true,
    });
    const handH = Math.max(7, Math.floor(mainH * 0.34));
    const detailH = Math.max(8, Math.floor(mainH * 0.36));
    const logH = Math.max(4, mainH - handH - detailH);
    const hand = this.addBox({
      top: mainTop,
      left: leftW,
      width: centerW,
      height: handH,
      label: '手牌 · 1-9 / Enter / 双击',
      scrollable: false,
    });
    const detail = this.addBox({
      top: mainTop + handH,
      left: leftW,
      width: centerW,
      height: detailH - 1,
      label: '卡牌详情',
      scrollable: true,
    });
    const log = this.addBox({
      top: mainTop + handH + detailH,
      left: leftW,
      width: centerW,
      height: logH,
      label: '战斗日志 · 滚轮',
      scrollable: true,
    });
    this.leftBox = left;
    this.rightBox = right;
    this.handBox = hand;
    this.detailBox = detail;
    this.logBox = log;
    left.setContent(this.playerPanel(run, battle));
    right.setContent(this.enemyPanel(run, battle));
    log.setContent((battle.log || []).slice(-80).map(logLine).join('\n'));
    log.setScrollPerc(100);

    const items = battle.hand.map((card, index) => ({
      label: `{${card.cost <= battle.player.chakra ? 'yellow-fg' : 'gray-fg'}}` +
        `${fitDisplay(card.name, Math.max(8, centerW - 18))}{/} ` +
        `{cyan-fg}费${card.cost}{/} ${TYPE_LABEL[card.type] || card.type}`,
      value: { type: 'play', cardId: card.id, handIndex: index, instanceId: card.instance_id },
      card,
    }));
    const handList = new ListPanel(this, {
      top: mainTop + 1,
      left: leftW + 1,
      width: Math.max(10, centerW - 2),
      height: handH - 2,
      title: '',
      items,
      onSelect: (item) => this.showCardDetail(detail, item.card),
      onActivate: (item) => this.resolveAction({ type: 'play', cardId: item.card.id }),
    });
    handList.box.style.border.fg = 'gray';
    this.handList = handList;
    this.activeList = handList;
    this.focusList = handList;
    this.focusTargets = [
      { kind: 'list', list: handList },
      { kind: 'box', box: log },
      { kind: 'box', box: left },
      { kind: 'box', box: right },
    ];
    this.focusBox = null;
    this.showCardDetail(detail, battle.hand.length ? battle.hand[0] : null);

    const buttonY = mainTop + handH + detailH - 1;
    const buttonWidth = Math.max(12, Math.floor((centerW - 4) / 3));
    this.makeButton({ top: buttonY, left: leftW + 1, width: buttonWidth, height: 1 }, '[打出选中]',
      () => this.activateSelected(), { bg: 'green' });
    this.makeButton({ top: buttonY, left: leftW + 2 + buttonWidth, width: buttonWidth, height: 1 }, '[使用秘卷]',
      () => this.openScrollModal(), { bg: 'cyan' });
    this.makeButton({ top: buttonY, left: leftW + 3 + buttonWidth * 2, width: buttonWidth, height: 1 }, '[结束回合]',
      () => this.resolveAction({ type: 'end' }), { bg: 'yellow' });
    this.setFooter('↑/↓ 手牌   Enter 打出   1-9 直接打出   E 结束回合   S 秘卷   Tab 焦点   D 卡组   ? 帮助   Q 退出');
    this.screen.render();
  }

  layoutTwoColumn(leftContent, title, headerContent) {
    this.clearContent();
    const W = this.screen.width;
    const H = this.screen.height;
    const mainTop = 3;
    const mainH = Math.max(10, H - 4);
    const leftW = Math.max(26, Math.floor(W * 0.30));
    const rightW = Math.max(30, W - leftW);
    const left = this.addBox({ top: mainTop, left: 0, width: leftW, height: mainH, label: '玩家', scrollable: true });
    const rightHeader = this.addBox({
      top: mainTop,
      left: leftW,
      width: rightW,
      height: 5,
      label: title,
      border: true,
      scrollable: false,
    });
    left.setContent(leftContent);
    rightHeader.setContent(headerContent);
    this.leftBox = left;
    this.rightBox = rightHeader;
    this.focusTargets = [{ kind: 'box', box: left }];
    return {
      leftW,
      rightW,
      mainTop,
      mainH,
      left,
      rightHeader,
      listTop: mainTop + 5,
      listLeft: leftW + 1,
      listWidth: rightW - 2,
      listHeight: Math.max(6, mainH - 5),
    };
  }

  pick(options) {
    this.currentBattle = null;
    this.updateHeader();
    const columns = this.layoutTwoColumn(options.leftContent, options.title, options.headerContent || '');
    const list = new ListPanel(this, {
      top: columns.listTop,
      left: columns.listLeft,
      width: columns.listWidth,
      height: columns.listHeight,
      title: options.listTitle || options.title,
      items: options.items,
      onActivate: options.onActivate || ((item) => this.resolveAction(item.value)),
      onSelect: options.onSelect || (() => {}),
    });
    this.activeList = list;
    this.focusList = list;
    this.focusTargets = [
      { kind: 'list', list },
      { kind: 'box', box: columns.left },
      { kind: 'box', box: columns.rightHeader },
    ];
    this.setFooter(options.footer || '↑/↓ 选择   Enter 确认   单击选中 / 双击执行   1-9 快捷   D 卡组   ? 帮助   Q 退出');
    this.screen.render();
    return new Promise((resolve) => {
      this.pending = { resolve };
    });
  }

  waitAction() {
    return new Promise((resolve) => {
      this.pending = { resolve };
    });
  }

  resolveAction(value) {
    if (!this.pending) return;
    const pending = this.pending;
    this.pending = null;
    pending.resolve(value);
  }

  activateSelected() {
    if (this.activeList) this.activeList.activate();
  }

  showCardDetail(box, card) {
    if (!box) return;
    box.setContent(this.cardDetail(card));
    this.screen.render();
  }

  cardDetail(card) {
    if (!card) return '{gray-fg}未选择卡牌{/}';
    const full = this.api.card(card.id);
    const upgraded = this.currentRun && (this.currentRun.upgraded_ids || []).includes(card.id);
    const lines = [
      `{bold}{white-fg}${full.name}${upgraded ? ' +' : ''}{/}`,
      `费用 {yellow-fg}${full.cost}{/}  ${TYPE_LABEL[full.type] || full.type}  ` +
        `{gray-fg}${ELEMENT_LABEL[full.element] || full.element || '无'}{/}`,
      `标签: ${(full.tags || []).map((tag) => `{cyan-fg}${tag}{/}`).join(' ') || '{gray-fg}无{/}'}`,
      '',
    ];
    if (full.description) lines.push(full.description);
    if (full.effects && full.effects.length) {
      lines.push('{yellow-fg}效果{/}');
      for (const effect of full.effects.slice(0, 8)) {
        let detail = effect.action;
        if (effect.value !== undefined) detail += ` ${effect.value}`;
        if (effect.hits && effect.hits > 1) detail += ` x${effect.hits}`;
        if (effect.key) detail += ` [${effect.key}]`;
        lines.push(`  {gray-fg}${detail}{/}`);
      }
    } else {
      lines.push('{gray-fg}（无直接效果数据）{/}');
    }
    return lines.join('\n');
  }

  mapProgress(run) {
    const layers = Array.isArray(run.map) ? run.map : [];
    return layers.map((layer, index) => {
      const kind = layer && layer.length ? layer[0].kind : 'COMBAT';
      const mark = NODE_MARK[kind] || '[?]';
      const label = `L${String(index + 1).padStart(2, '0')}${mark}`;
      return index === run.layer ? `{cyan-fg}${label}{/}` : `{gray-fg}${label}{/}`;
    }).join(' ');
  }

  playerPanel(run, battle) {
    const p = battle ? battle.player : null;
    const lines = [
      `{cyan-fg}{bold}${ROUTE_LABEL[run.route] || run.route}{/}`,
      `第 ${run.act} 章  {gray-fg}第 ${run.layer + 1}/12 层{/}`,
      `HP  ${hpBar(p ? p.hp : run.hp, p ? p.max_hp : run.max_hp, 12)}`,
    ];
    if (battle) {
      lines.push(
        `护甲 {cyan-fg}${p.block}{/}   查克拉 {blue-fg}${p.chakra}/${p.max_chakra}{/}`,
        `速度 {gray-fg}${p.speed}{/}   影分身 {cyan-fg}${p.clones}/${p.clone_cap}{/}`,
        `仙术 {green-fg}${p.nature_energy}{/}  尾兽 {magenta-fg}${p.bijuu_rage}{/}  失明 {red-fg}${p.blindness}{/}`,
        `状态: ${statusText(p.statuses)}`
      );
      if (battle.summons && battle.summons.length) {
        lines.push('{yellow-fg}通灵兽{/}');
        for (const summon of battle.summons) {
          lines.push(`  ${summon.name}  HP ${summon.hp}  回合 ${summon.duration}`);
        }
      } else {
        lines.push('{gray-fg}通灵兽: 无{/}');
      }
      if (battle.scrolls && battle.scrolls.length) {
        lines.push('{cyan-fg}秘卷{/}');
        for (const scroll of battle.scrolls) {
          lines.push(`  ${this.api.card(scroll.id).name}  CD ${scroll.cooldown}`);
        }
      } else {
        lines.push('{gray-fg}秘卷: 无{/}');
      }
    } else {
      lines.push(
        `金币 {yellow-fg}${run.ryo}{/}  牌组 {gray-fg}${run.deck.length} 张{/}`,
        `查克拉恢复 {blue-fg}${run.base_chakra}{/}`,
        `通灵: {gray-fg}战斗内显示{/}`
      );
      if (run.scrolls && run.scrolls.length) {
        lines.push('{cyan-fg}秘卷{/} ' + run.scrolls.map((id) => this.api.card(id).name).join('  '));
      } else {
        lines.push('{gray-fg}秘卷: 无{/}');
      }
      lines.push('{gray-fg}[D / 顶栏“卡组”] 查看完整牌组{/}');
    }
    lines.push('{yellow-fg}秘宝{/}');
    if (run.relics && run.relics.length) {
      for (const id of run.relics) lines.push(`  ${this.api.relic(id).name}`);
    } else {
      lines.push('  {gray-fg}无{/}');
    }
    return lines.join('\n');
  }

  enemyPanel(run, battle) {
    const enemy = battle.enemy;
    const ai = battle.enemy_ai || {};
    const lines = [
      `{red-fg}{bold}${enemy.name}{/}`,
      ai.stage ? `阶段: {magenta-fg}${ai.stage}{/}` : '',
      `HP  ${hpBar(enemy.hp, enemy.max_hp, 12)}`,
      `护甲 {cyan-fg}${enemy.block}{/}  速度 {gray-fg}${enemy.speed}{/}`,
      `闪避 {gray-fg}${Math.round((enemy.dodge || 0) * 100)}%{/}`,
      '',
      '{yellow-fg}{bold}下回合意图{/}',
      `{yellow-fg}${ai.intent || ai.last_skill || '未知'}{/}`,
      '',
      '{magenta-fg}Boss 机制{/}',
    ];
    if (ai.mirror_shield > 0) lines.push(`  冰镜护盾: ${ai.mirror_shield} (3 面)`);
    if (ai.izanagi_left > 0) lines.push(`  写轮眼计数: ${ai.izanagi_left}/5`);
    if (ai.space) lines.push(`  当前空间: ${ai.space}`);
    if (ai.reflecting) lines.push('  神罗天征: 弹反窗口');
    if (ai.intangible) lines.push('  神威: 虚化中');
    if (!ai.mirror_shield && !ai.izanagi_left && !ai.space && !ai.reflecting && !ai.intangible) {
      lines.push('  {gray-fg}无{/}');
    }
    lines.push('', '{magenta-fg}异常状态{/}', statusText(enemy.statuses));
    return lines.filter((line) => line !== '').join('\n');
  }

  bindKeys() {
    const screen = this.screen;
    screen.key(['C-c'], () => this.requestQuit());
    screen.key(['q', 'Q'], () => this.requestQuit());
    screen.key(['?', 'h', 'H', 'f1'], () => this.openHelp());
    screen.key(['d', 'D'], () => this.openDeck());
    screen.key(['e', 'E'], () => {
      if (this.currentBattle && this.pending) this.resolveAction({ type: 'end' });
    });
    screen.key(['S'], () => {
      if (this.currentBattle && this.pending) this.openScrollModal();
    });
    screen.key(['s'], () => this.moveActive(1));
    screen.key(['w', 'W', 'up'], () => this.moveActive(-1));
    screen.key(['down'], () => this.moveActive(1));
    screen.key(['x', 'X'], () => this.moveActive(1));
    screen.key(['tab'], () => this.cycleFocus());
    screen.key(['enter', 'return'], () => {
      if (this.modal && this.modalList) this.modalList.activate();
      else if (this.activeList) this.activeList.activate();
    });
    screen.key(['escape'], () => {
      if (this.modal) this.closeModal();
    });
    for (let i = 1; i <= 9; i += 1) {
      screen.key([String(i)], () => {
        const list = this.modal && this.modalList ? this.modalList : this.activeList;
        if (!list) return;
        if (i <= list.items.length) {
          list.select(i - 1);
          list.activate();
        }
      });
    }
  }

  moveActive(delta) {
    if (this.modal && this.modalList) {
      this.modalList.move(delta);
      return;
    }
    if (this.focusBox) {
      this.focusBox.scroll(delta);
      this.screen.render();
      return;
    }
    if (this.activeList) this.activeList.move(delta);
  }

  cycleFocus() {
    if (this.modal) return;
    if (!this.focusTargets.length) return;
    let index = this.focusTargets.findIndex((target) =>
      (target.kind === 'list' && target.list === this.focusList) ||
      (target.kind === 'box' && target.box === this.focusBox));
    index = (index + 1) % this.focusTargets.length;
    for (const target of this.focusTargets) {
      if (target.kind === 'box' && target.box) target.box.style.border.fg = 'gray';
      if (target.kind === 'list') target.list.render();
    }
    const target = this.focusTargets[index];
    if (target.kind === 'list') {
      this.focusBox = null;
      this.focusList = target.list;
      this.activeList = target.list;
      target.list.render();
      this.setFooter('焦点: 列表   ↑/↓ 选择  Enter 执行  Tab 切换  D 卡组  ? 帮助  Q 退出');
    } else {
      this.focusList = null;
      this.focusBox = target.box;
      this.setFooter('焦点: 面板   滚轮/↑↓ 滚动  Tab 切换  D 卡组  ? 帮助  Q 退出');
      target.box.style.border.fg = 'cyan';
    }
    this.screen.render();
  }

  bindMouse() {
    this.screen.on('mouse', (data) => {
      if (!data || !this.screen) return;
      const action = data.action;
      if (action === 'wheelup' || action === 'wheeldown') {
        const delta = action === 'wheelup' ? -1 : 1;
        if (this.modal && this.modalList && this.inRect(this.modalList, data)) {
          this.modalList.handleWheel(delta);
        } else if (this.logBox && this.inRect(this.logBox, data)) {
          this.logBox.scroll(delta);
          this.screen.render();
        } else if (this.activeList && this.inRect(this.activeList, data)) {
          this.activeList.handleWheel(delta);
        }
        return;
      }
      if (action && action !== 'mousedown') return;
      if (this.handleButtonClick(data)) return;
      if (this.modal && this.modalList && this.inRect(this.modalList, data)) {
        const row = data.y - this.modalList.top - 1;
        this.modalList.handleClick(row);
        return;
      }
      if (this.activeList && this.inRect(this.activeList, data)) {
        this.focusBox = null;
        this.focusList = this.activeList;
        const row = data.y - this.activeList.top - 1;
        this.activeList.handleClick(row);
        return;
      }
      if (this.logBox && this.inRect(this.logBox, data)) {
        this.focusBox = this.logBox;
        this.focusList = null;
      }
    });
  }

  inRect(target, data) {
    if (!target) return false;
    return data.x >= target.left && data.x < target.left + target.width &&
      data.y >= target.top && data.y < target.top + target.height;
  }

  handleButtonClick(data) {
    const buttons = this.modal
      ? this.buttons.filter((button) => button.modal)
      : this.buttons.filter((button) => !button.modal);
    for (const button of buttons) {
      if (data.x >= button.left && data.x < button.left + button.width &&
          data.y >= button.top && data.y < button.top + button.height) {
        button.action();
        return true;
      }
    }
    return false;
  }

  openHelp() {
    const text = [
      '{cyan-fg}{bold}NARUTO · 忍界轮回{/}',
      '',
      '键盘：',
      '  ↑/↓ 或 W/S        切换选项（战斗中 S 打开秘卷）',
      '  Enter             确认 / 打出选中卡牌',
      '  1-9               快捷选择并执行对应项',
      '  Tab               切换列表/日志/面板焦点',
      '  E                 结束回合',
      '  Shift+S / S       打开秘卷选择（小写 s 仍可下移）',
      '  D                 查看完整卡组',
      '  ? / H             本帮助',
      '  Q                 退出并清理后台',
      '',
      '鼠标：',
      '  单击卡牌/节点/选项仅选中；双击执行。',
      '  点击 [打出选中] / [使用秘卷] / [结束回合] 按钮执行。',
      '  滚轮滚动战斗日志、卡组或长列表。',
      '',
      'Windows 提示：',
      '  所有图标均为纯文本标签；不依赖 Emoji 宽度。',
      '  退出时会先释放鼠标捕获，再清理 Python 后端。',
    ].join('\n');
    this.openModal('帮助', text, null);
  }

  openDeck() {
    if (!this.currentRun) {
      this.showMessage('卡组', '尚未开始战役。');
      return;
    }
    const items = this.currentRun.deck.map((card) => {
      const full = this.api.card(card.card_id);
      return {
        label: `${full.name}${card.upgraded ? ' +' : ''}  {cyan-fg}费${full.cost}{/} ${TYPE_LABEL[full.type] || full.type}`,
        value: card,
      };
    });
    this.openModal('卡组详情', `共 ${items.length} 张。滚轮或 ↑/↓ 翻页，点击关闭。`, items,
      () => this.closeModal());
  }

  openScrollModal() {
    const battle = this.currentBattle;
    if (!battle) return;
    const scrolls = battle.scrolls || [];
    if (!scrolls.length) {
      this.showMessage('秘卷', '当前没有装备秘卷。');
      return;
    }
    const items = scrolls.map((scroll) => ({
      label: `${this.api.card(scroll.id).name}  CD ${scroll.cooldown}${scroll.cooldown > 0 ? ' {gray-fg}(不可用){/}' : ''}`,
      value: scroll.id,
      disabled: scroll.cooldown > 0,
    }));
    this.openModal('选择秘卷', '选中后回车；冷却中的秘卷不可用。', items, (item) => {
      this.closeModal();
      this.resolveAction({ type: 'scroll', cardId: item.value });
    });
  }

  showMessage(title, text) {
    return new Promise((resolve) => {
      this.openModal(title, text, null, null, { onClose: resolve });
    });
  }

  openModal(title, text, items, onActivate, extra = {}) {
    this.closeModal();
    this.previousActiveList = this.activeList;
    const W = this.screen.width;
    const H = this.screen.height;
    const width = Math.max(50, Math.floor(W * 0.72));
    const height = Math.max(10, Math.floor(H * 0.72));
    const top = Math.max(1, Math.floor((H - height) / 2));
    const left = Math.max(1, Math.floor((W - width) / 2));
    const shade = blessed.box({
      parent: this.screen,
      top: 0,
      left: 0,
      width: '100%',
      height: '100%',
      style: { bg: 'black' },
    });
    const modal = blessed.box({
      parent: this.screen,
      top,
      left,
      width,
      height,
      border: { type: 'line' },
      label: ` ${title} `,
      tags: true,
      mouse: true,
      scrollable: !items,
      alwaysScroll: !items,
      padding: { left: 1, right: 1 },
      style: { border: { fg: 'cyan' }, fg: 'white', bg: 'black' },
      content: items ? fitDisplay(text, width - 4) : text,
    });
    const closeButton = blessed.box({
      parent: this.screen,
      top: top + height - 2,
      left: left + 2,
      width: 12,
      height: 1,
      tags: true,
      mouse: true,
      content: '[关闭]',
      style: { fg: 'black', bg: 'cyan' },
    });
    this.modalBoxes = [shade, modal, closeButton];
    this.modal = { title, onClose: extra.onClose };
    this.buttons.push({
      left: left + 2,
      top: top + height - 2,
      width: 12,
      height: 1,
      action: () => this.closeModal(),
      modal: true,
    });
    let modalList = null;
    if (items && items.length) {
      modalList = new ListPanel(this, {
        top: top + 2,
        left: left + 2,
        width: width - 4,
        height: height - 5,
        title: '列表',
        items,
        onActivate: onActivate || ((item) => {
          if (extra.onClose) {
            this.closeModal();
            extra.onClose(item);
          }
        }),
        onSelect: extra.onSelect || (() => {}),
      });
      modalList.box.style.border.fg = 'cyan';
      this.modalList = modalList;
      this.modalBoxes.push(modalList.box);
      this.activeList = modalList;
    } else {
      this.modalList = null;
    }
    this.screen.render();
  }

  closeModal() {
    if (!this.modal && !this.modalBoxes.length) return;
    const resolve = this.modal && this.modal.onClose;
    for (const box of this.modalBoxes) {
      try { box.destroy(); } catch { /* noop */ }
    }
    this.modalBoxes = [];
    this.modal = null;
    this.modalList = null;
    this.modalDetailBox = null;
    if (this.previousActiveList) {
      this.activeList = this.previousActiveList;
      this.focusList = this.previousActiveList;
      this.previousActiveList = null;
    }
    this.buttons = this.buttons.filter((button) => !button.modal);
    if (resolve) resolve();
    if (this.screen) this.screen.render();
  }

  async mainMenu() {
    if (this.closed) return;
    this.currentRun = null;
    this.currentBattle = null;
    this.updateHeader();
    const health = await this.api.health();
    const saves = await this.api.listSaves();
    const choices = [
      { label: '{green-fg}[1]{/} 新游戏', value: { type: 'new' } },
      { label: `{blue-fg}[2]{/} 读档 (${saves.length})`, value: { type: 'load' } },
      { label: `{magenta-fg}[3]{/} 无尽轮回塔 (${saves.filter((save) => save.victory).length} 个通关档)`,
        value: { type: 'endless' } },
      { label: '{gray-fg}[0]{/} 退出', value: { type: 'quit' } },
    ];
    const left = [
      '{cyan-fg}{bold}NARUTO{/}',
      '{gray-fg}忍界轮回{/}',
      '',
      `卡池: {cyan-fg}${health.cards}{/} 张`,
      `敌人: {cyan-fg}${health.enemies}{/} 名`,
      `Chaos: ${health.chaos_unlocked ? '{green-fg}已解锁{/}' : '{gray-fg}未解锁{/}'}`,
      '',
      '{gray-fg}鼠标单击选中，双击执行。{/}',
      '{gray-fg}Enter 确认，方向键移动。{/}',
    ].join('\n');
    const choice = await this.pick({
      leftContent: left,
      title: '主菜单',
      headerContent: '选择一项开始。',
      listTitle: '菜单',
      items: choices,
      footer: '↑/↓ 选择   Enter 确认   单击选中 / 双击执行   ? 帮助   Q 退出',
    });
    if (!choice || choice.type === 'quit') {
      this.safeDestroy();
      return;
    }
    if (choice.type === 'load') {
      const run = await this.loadFlow(saves);
      if (run) await this.campaign(run);
      if (!this.closed) return this.mainMenu();
      return;
    }
    if (choice.type === 'endless') {
      const run = await this.endlessFlow(saves);
      if (run) await this.campaign(run);
      if (!this.closed) return this.mainMenu();
      return;
    }
    const run = await this.newGameFlow();
    if (run) await this.campaign(run);
    if (!this.closed) return this.mainMenu();
  }

  async newGameFlow() {
    const health = await this.api.health();
    const routes = [
      { label: '漩涡一族  {gray-fg}影分身 / 螺旋丸 / 飞雷神 / 仙术{/}', value: 'UZUMAKI' },
      { label: '宇智波一族  {gray-fg}火遁 / 写轮眼 / 须佐能乎 / 轮回眼{/}', value: 'UCHIHA' },
    ];
    if (health.chaos_unlocked) {
      routes.push({ label: '六道混血  {cyan-fg}漩涡 + 宇智波混合卡池{/}', value: 'CHAOS' });
    }
    const route = await this.pick({
      leftContent: this.playerPanel({ route: 'UZUMAKI', act: 1, layer: 0, hp: 100, max_hp: 100, ryo: 0,
        deck: [], relics: [], scrolls: [], base_chakra: 3, difficulty: 0, chaos: false }, null),
      title: '选择宗族',
      headerContent: '宗族决定初始牌组与卡池。',
      items: routes,
    });
    if (!route || route.type === 'quit') return null;
    const difficultyChoices = Array.from({ length: 6 }, (_, index) => ({
      label: `Lv.${index}  {gray-fg}${['标准试炼', '精英强化、商店 +20%', '开局通缉令',
        'Boss 护甲 + 霸体', '营地削弱、掉落减少', '修罗终局：追加终结谷'][index]}{/}`,
      value: index,
    }));
    const difficulty = await this.pick({
      leftContent: this.playerPanel({ route, act: 1, layer: 0, hp: 100, max_hp: 100, ryo: 0,
        deck: [], relics: [], scrolls: [], base_chakra: 3, difficulty: 0, chaos: route === 'CHAOS' }, null),
      title: '选择难度',
      headerContent: '难度越高，风险与奖励越大。',
      items: difficultyChoices,
    });
    if (difficulty === null || difficulty.type === 'quit') return null;
    try {
      const run = await this.api.createRun({ route, difficulty, chaos: route === 'CHAOS' });
      return run;
    } catch (error) {
      await this.showMessage('开局失败', String(error.message || error));
      return null;
    }
  }

  async loadFlow(saves) {
    if (!saves.length) {
      await this.showMessage('读档', '暂无存档。');
      return null;
    }
    const items = saves.map((save) => ({
      label: `[${save.slot}] ${ROUTE_LABEL[save.route] || save.route} Lv.${save.difficulty} ` +
        `第${save.act}章 ${save.hp}/${save.max_hp} HP${save.victory ? ' {green-fg}通关{/}' : ''}`,
      value: save.slot,
    }));
    items.push({ label: '{gray-fg}返回{/}', value: null });
    const slot = await this.pick({
      leftContent: this.playerPanel({ route: 'UZUMAKI', act: 1, layer: 0, hp: 100, max_hp: 100, ryo: 0,
        deck: [], relics: [], scrolls: [], base_chakra: 3, difficulty: 0, chaos: false }, null),
      title: '读档',
      headerContent: '地图边界存档。',
      items,
    });
    if (!slot || slot.type === 'quit') return null;
    try {
      return await this.api.loadGame(slot);
    } catch (error) {
      await this.showMessage('读档失败', String(error.message || error));
      return null;
    }
  }

  async endlessFlow(saves) {
    const completed = saves.filter((save) => save.victory);
    if (!completed.length) {
      await this.showMessage('无尽轮回塔', '需要先通关任意路线。');
      return null;
    }
    const items = completed.map((save) => ({
      label: `[${save.slot}] ${ROUTE_LABEL[save.route] || save.route} Lv.${save.difficulty} ` +
        `${save.deck_size} 张牌组 · 第 ${save.endless_floor} 层`,
      value: save.slot,
    }));
    items.push({ label: '{gray-fg}返回{/}', value: null });
    const slot = await this.pick({
      leftContent: this.playerPanel({ route: 'UZUMAKI', act: 4, layer: 0, hp: 100, max_hp: 100, ryo: 0,
        deck: [], relics: [], scrolls: [], base_chakra: 6, difficulty: 0, chaos: false }, null),
      title: '无尽轮回塔',
      headerContent: '敌人每层 HP/攻击 +15%。',
      items,
    });
    if (!slot || slot.type === 'quit') return null;
    try {
      const source = await this.api.loadGame(slot);
      return await this.api.startEndless(source.run_id);
    } catch (error) {
      await this.showMessage('无尽模式失败', String(error.message || error));
      return null;
    }
  }

  async campaign(run) {
    let current = run;
    while (!this.closed) {
      current = await this.api.getRun(current.run_id);
      this.currentRun = current;
      this.currentBattle = null;
      this.updateHeader();
      if (current.game_over || current.victory) {
        await this.endScreen(current);
        return;
      }
      if (current.battle_active) {
        current = await this.battleLoop(current);
        continue;
      }
      if (current.pending) {
        if (current.pending.type === 'REWARDS') current = await this.rewardStep(current);
        else if (current.pending.type === 'REST') current = await this.restStep(current);
        else if (current.pending.type === 'SHOP') current = await this.shopStep(current);
        else if (current.pending.type === 'EVENT') current = await this.eventStep(current);
        else throw new Error(`未知待处理状态: ${current.pending.type}`);
        continue;
      }
      const result = await this.mapStep(current);
      if (result === null) return;
      current = result;
    }
  }

  async mapStep(run) {
    const saves = await this.api.listSaves();
    const left = this.playerPanel(run, null);
    const items = run.current_nodes.map((node) => ({
      label: `{yellow-fg}${NODE_MARK[node.kind] || '[?]'}{/} ${NODE_LABEL[node.kind] || node.label} ` +
        `${node.enemy_id ? `{gray-fg}${node.enemy_id}{/}` : ''}`,
      value: { type: 'node', nodeId: node.id },
    }));
    items.push({ label: '{cyan-fg}保存游戏{/}', value: { type: 'save' } });
    items.push({ label: '{gray-fg}返回主菜单{/}', value: { type: 'menu' } });
    const action = await this.pick({
      leftContent: left,
      title: `第 ${run.act} 章 · 第 ${run.layer + 1}/12 层`,
      headerContent: `进度 ${this.mapProgress(run)}\n可选节点 ${run.current_nodes.length} 个。金币 ${run.ryo}。` +
        `{gray-fg}已存档 ${saves.length} 个{/}`,
      listTitle: '分支节点',
      items,
      footer: '↑/↓ 选路   Enter 进入   单击选中 / 双击进入   选择“保存游戏”或“返回主菜单”   Q 退出   D 卡组   ? 帮助',
    });
    if (!action || action.type === 'quit') {
      this.safeDestroy();
      return null;
    }
    if (action.type === 'menu') return null;
    if (action.type === 'save') {
      const slot = `run-${run.run_id.slice(0, 8)}`;
      try {
        await this.api.saveGame(run.run_id, slot);
        await this.showMessage('保存成功', `已保存到 ${slot}`);
      } catch (error) {
        await this.showMessage('保存失败', String(error.message || error));
      }
      return run;
    }
    try {
      await this.api.chooseNode(run.run_id, action.nodeId);
      return await this.api.getRun(run.run_id);
    } catch (error) {
      await this.showMessage('节点不可用', String(error.message || error));
      return run;
    }
  }

  async battleLoop(run) {
    while (!this.closed) {
      let battle;
      try {
        battle = await this.api.getBattle(run.run_id);
      } catch {
        return await this.api.getRun(run.run_id);
      }
      this.currentBattle = battle;
      const action = await this.battlePrompt(run, battle);
      if (!action || action.type === 'quit') {
        this.safeDestroy();
        return run;
      }
      try {
        if (action.type === 'play') {
          await this.api.play(run.run_id, action.cardId, 'ENEMY', action.handIndex, action.instanceId);
        } else if (action.type === 'scroll') {
          await this.api.useScroll(run.run_id, action.cardId);
        } else if (action.type === 'end') {
          await this.api.endTurn(run.run_id);
        }
      } catch (error) {
        await this.showMessage('行动失败', String(error.message || error));
      }
      run = await this.api.getRun(run.run_id);
      if (run.pending || run.game_over || run.victory || !run.battle_active) return run;
    }
    return run;
  }

  async battlePrompt(run, battle) {
    this.clearContent();
    this.currentRun = run;
    this.currentBattle = battle;
    this.updateHeader();
    this.layoutBattle(run, battle);
    return this.waitAction();
  }

  async rewardStep(run) {
    const pending = run.pending;
    const items = pending.cards.map((id, index) => ({
      label: `[${index + 1}] ${this.api.card(id).name} {cyan-fg}费${this.api.card(id).cost}{/} ` +
        `{gray-fg}${(this.api.card(id).tags || []).join(' ')}{/}`,
      value: id,
    }));
    items.push({ label: '{gray-fg}放弃卡牌奖励{/}', value: { type: 'skip' } });
    const left = this.playerPanel(run, null);
    const action = await this.pick({
      leftContent: left,
      title: '战斗胜利',
      headerContent: `获得 {yellow-fg}${pending.gold}{/} 金币` +
        `${pending.relic ? ` · 秘宝 {yellow-fg}${this.api.relic(pending.relic).name}{/}` : ''}` +
        `${pending.scroll ? ` · 秘卷 {cyan-fg}${this.api.card(pending.scroll).name}{/}` : ''}`,
      listTitle: '三选一',
      items,
      footer: '↑/↓ 选卡   Enter 领取   单击选中 / 双击领取   Q 退出',
    });
    if (!action || action.type === 'quit') {
      this.safeDestroy();
      return run;
    }
    try {
      const result = await this.api.claimReward(run.run_id,
        action.type === 'skip' ? null : action.value);
      return result;
    } catch (error) {
      await this.showMessage('领取失败', String(error.message || error));
      return run;
    }
  }

  async restStep(run) {
    const pending = run.pending;
    const items = (pending.options || []).map((option) => ({
      label: `${option.label}${option.description ? `  {gray-fg}${option.description}{/}` : ''}`,
      value: option.id,
      disabled: option.available === false,
    }));
    const action = await this.pick({
      leftContent: this.playerPanel(run, null),
      title: '休息营地 / 修行点',
      headerContent: '选择 1 项执行。',
      listTitle: '休息选项',
      items,
      footer: '↑/↓ 选择   Enter 确认   单击选中 / 双击确认   Q 退出',
    });
    if (!action || action.type === 'quit') {
      this.safeDestroy();
      return run;
    }
    let targetUid = null;
    let choice = null;
    if (action.value === 'REFINE' || action.value === 'PURIFY') {
      const cardItems = run.deck.map((card) => ({
        label: `${this.api.card(card.card_id).name}${card.upgraded ? ' +' : ''}`,
        value: card.uid,
      }));
      cardItems.push({ label: '{gray-fg}返回{/}', value: null });
      const picked = await this.pick({
        leftContent: this.playerPanel(run, null),
        title: action.value === 'REFINE' ? '选择升级卡牌' : '选择移除卡牌',
        headerContent: '单击选中 / 双击确认。',
        listTitle: '牌组',
        items: cardItems,
      });
      if (!picked || picked.type === 'quit') return run;
      targetUid = picked.value;
      if (!targetUid) return run;
    }
    if (action.value === 'TRAIN') {
      const picked = await this.pick({
        leftContent: this.playerPanel(run, null),
        title: '血脉/秘术特训',
        headerContent: '每章限 1 次。',
        listTitle: '特训方向',
        items: [
          { label: '最大 HP +10', value: 'HP' },
          { label: '首回合查克拉熟练度 +1', value: 'CHAKRA' },
        ],
      });
      if (!picked || picked.type === 'quit') return run;
      choice = picked.value;
    }
    try {
      return await this.api.rest(run.run_id, action.value, targetUid, choice);
    } catch (error) {
      await this.showMessage('休息行动失败', String(error.message || error));
      return run;
    }
  }

  async shopStep(run) {
    while (!this.closed) {
      const pending = run.pending;
      const items = (pending.stock || []).map((item) => ({
        label: `${item.name}  {yellow-fg}${item.price} 两{/}`,
        value: item.id,
      }));
      items.push({ label: '{gray-fg}离开商店{/}', value: '__LEAVE__' });
      const action = await this.pick({
        leftContent: this.playerPanel(run, null),
        title: '黑市 / 一乐拉面',
        headerContent: `金币 {yellow-fg}${run.ryo}{/}。购买后列表刷新。`,
        listTitle: '商品',
        items,
        footer: '↑/↓ 选择   Enter 购买   单击选中 / 双击购买   离开商店结束节点',
      });
      if (!action || action.type === 'quit') {
        this.safeDestroy();
        return run;
      }
      if (action.value === '__LEAVE__') {
        try {
          return await this.api.leaveShop(run.run_id);
        } catch (error) {
          await this.showMessage('离开失败', String(error.message || error));
          return run;
        }
      }
      try {
        run = await this.api.buy(run.run_id, action.value);
      } catch (error) {
        await this.showMessage('购买失败', String(error.message || error));
      }
    }
    return run;
  }

  async eventStep(run) {
    const event = run.pending.event;
    const items = (event.options || []).map((option) => ({
      label: `${option.label}${option.description ? `  {gray-fg}${option.description}{/}` : ''}`,
      value: option.id,
    }));
    const action = await this.pick({
      leftContent: this.playerPanel(run, null),
      title: `奇遇 · ${event.name}`,
      headerContent: event.text || '',
      listTitle: '抉择',
      items,
      footer: '↑/↓ 选择   Enter 确认   单击选中 / 双击确认   Q 退出',
    });
    if (!action || action.type === 'quit') {
      this.safeDestroy();
      return run;
    }
    try {
      return await this.api.resolveEvent(run.run_id, action.value);
    } catch (error) {
      await this.showMessage('事件结算失败', String(error.message || error));
      return run;
    }
  }

  async endScreen(run) {
    const isVictory = run.victory;
    const items = [];
    if (isVictory) {
      items.push({ label: '进入无尽轮回塔', value: 'endless' });
      items.push({ label: '保存通关档', value: 'save' });
    }
    items.push({ label: isVictory ? '返回主菜单' : '返回主菜单', value: 'menu' });
    const action = await this.pick({
      leftContent: this.playerPanel(run, null),
      title: isVictory ? '通 关' : '战 败',
      headerContent: isVictory
        ? '六道混血模式已解锁（首次通关）。'
        : '本轮结束。',
      listTitle: '结算',
      items,
    });
    if (action && action.type !== 'quit' && action.value === 'save') {
      try {
        await this.api.saveGame(run.run_id, `victory-${run.run_id.slice(0, 8)}`);
        await this.showMessage('保存成功', '通关档已保存。');
      } catch (error) {
        await this.showMessage('保存失败', String(error.message || error));
      }
    }
    if (action && action.value === 'endless') {
      try {
        const next = await this.api.startEndless(run.run_id);
        await this.campaign(next);
      } catch (error) {
        await this.showMessage('无尽模式失败', String(error.message || error));
      }
    }
  }
}

module.exports = { Tui, ListPanel, displayWidth, padDisplay };
