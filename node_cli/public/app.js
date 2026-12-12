'use strict';

/* NARUTO local web client. All requests stay on /api/* and are proxied to
 * the local FastAPI process by node_cli/server.js; no CORS is involved. */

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
  NONE: '无', FIRE: '火', WIND: '风', LIGHTNING: '雷', EARTH: '土', WATER: '水',
  YIN: '阴', YANG: '阳', NATURE: '自然', BIJUU: '尾兽', SPACE_TIME: '时空',
  SIX_PATHS: '六道', GRAVITY: '引力', REPULSION: '斥力',
};

const STATUS_GLOSSARY = {
  SHADOW_CLONE: 'SHADOW_CLONE',
  PHANTOM_EVASION: 'PHANTOM_EVASION',
  BLINDNESS: 'BLINDNESS',
  BURN: 'BURN',
  AMATERASU: 'BLACK_FLAME',
  BLEED: 'TEAR',
  POISON: 'POISON',
  PARALYZE: 'PARALYZE',
  ROOT: 'ROOT',
  BIND: 'ROOT',
  STUN: 'STUN',
  CONFUSE: 'GENJUTSU_CONFUSE',
  BLIND: 'BLIND_ACC',
  FROST: 'FROSTBITE',
  WEAKEN: 'WEAK',
  VULNERABLE: 'VULNERABLE',
  SEAL: 'SEAL',
  CHAKRA_LOCK: 'CHAKRA_LOCK',
  SUPER_ARMOR: 'SUPER_ARMOR',
  SHARINGAN: 'SHARINGAN',
  IZANAGI: 'IZANAGI',
  IZANAMI: 'IZANAMI',
  INTANGIBLE: 'INTANGIBLE',
  HIRAISHIN_MARK: 'HIRAISHIN_MARK',
  THUNDERCLOUD: 'THUNDERCLOUD',
  FROSTBITE: 'FROSTBITE',
};

const STATUS_LABEL = {
  BURN: '灼烧', AMATERASU: '黑炎', BLEED: '流血', POISON: '中毒', PARALYZE: '麻痹',
  STUN: '眩晕', ROOT: '定身', SEAL: '封印', WEAKEN: '虚弱', CONFUSE: '混乱',
  VULNERABLE: '易伤', BLINDNESS: '失明', CHARGE: '蓄力', DODGE: '闪避', GUARD: '替身守护',
  SAGE_MODE: '仙人模式', KCM: '九尾查克拉', SIX_PATHS: '六道', MANGEKYO: '万花筒',
  ETERNAL_MANGEKYO: '永恒万花筒', SUSANOO: '须佐能乎', FULL_SUSANOO: '完全体须佐',
  RINNEGAN: '轮回眼', CHAKRA_LOCK: '查克拉锁', CARD_COST_UP: '手牌加费',
  FROST: '冻伤', SPORE: '孢子', BOMB: '粘土炸弹', DECAY: '腐朽',
  LAVA_SPACE: '熔岩空间', ICE_SPACE: '冰雪空间', GRAVITY_SPACE: '超重力空间',
  REFLECT: '反射', INTANGIBLE: '虚化', CONTROL_IMMUNITY: '霸体', SHARINGAN: '写轮眼',
  CURSE: '咒印', OPEN_GATE: '开门', HEAL_PER_TURN: '每回合回复',
  CHAKRA_PER_TURN: '每回合查克拉', BLOCK_PER_TURN: '每回合护甲',
  FIRST_BIG_HIT_HALVE: '首次重击减半', CHEAT_DEATH: '锁血',
  CLONE_VOLLEY_BONUS: '分身齐射强化', TOOL_FLAT: '忍具加伤',
  TAIJUTSU_FLAT: '体术加伤', NINJUTSU_FLAT: '忍术加伤',
  ALL_DAMAGE_FLAT: '全伤加成', PARALYZE_DAMAGE: '麻痹增伤', BURN_BONUS: '灼烧强化',
  SEAL_HEAL: '封印回复', DODGE_COUNTER: '闪避反击', BLINDNESS_RECOVERY: '失明恢复',
  LOW_HP_CHAKRA: '残血查克拉', LOW_HP_DAMAGE: '残血增伤', ULTIMATE_DISCOUNT: '终极减费',
  SCROLL_CD_REDUCTION: '秘卷冷却缩减', POISON_IMMUNE: '毒免疫',
  SUMMON_DURATION_BONUS: '通灵延时', METEOR: '天碍震星', RINNEGAN_SHADOW: '轮墓影子',
};

const DIFFICULTY_NOTE = [
  '标准试炼',
  '精英强化，商店 +20%',
  '开局通缉令',
  'Boss 获得护甲与霸体',
  '营地回复削弱，稀有掉落减少',
  '修罗终局：辉夜后追加终结谷',
];

const state = {
  health: null,
  cards: new Map(),
  relics: new Map(),
  events: new Map(),
  glossary: new Map(),
  glossaryAliases: new Map(),
  glossaryEntries: [],
  uiLabels: {},
  uiAttributes: {},
  uiAliases: {},
  saves: [],
  run: null,
  battle: null,
  menuRoute: 'UZUMAKI',
  menuDifficulty: 0,
  selectedCard: 0,
  selectedNode: null,
  restAction: null,
  restTarget: null,
  modal: null,
  busy: false,
  booted: false,
  tooltipTarget: null,
};

const dom = {};

function $(id) {
  return document.getElementById(id);
}

function escapeHtml(value) {
  return String(value == null ? '' : value)
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&#39;');
}

function card(id) {
  return state.cards.get(id) || { id, name: id, cost: 0, type: 'NINJUTSU', element: 'NONE', tags: [], effects: [] };
}

function relic(id) {
  return state.relics.get(id) || { id, name: id, rarity: 'COMMON', effects: {} };
}

function routeLabel(route) {
  return ROUTE_LABEL[route] || route;
}

function glossaryEntry(key) {
  if (!key) return null;
  const normalized = String(key).trim().toUpperCase();
  return state.glossary.get(normalized) ||
    state.glossary.get(state.glossaryAliases.get(normalized)) ||
    state.glossary.get(String(state.glossaryAliases.get(normalized) || '').toUpperCase()) ||
    null;
}

function glossaryAttr(key) {
  return key ? ` data-glossary="${escapeHtml(key)}"` : '';
}

function glossaryName(key) {
  return glossaryEntry(key)?.name || key;
}

function hpBar(current, max, extraClass = '') {
  const percent = Math.max(0, Math.min(100, Math.round((current / Math.max(1, max)) * 100)));
  const tone = percent <= 25 ? 'danger' : percent <= 55 ? 'warn' : '';
  return `<div class="hp-bar ${tone} ${extraClass}"><span style="width:${percent}%"></span></div>`;
}

const HIDDEN_STATUSES = new Set(['PHANTOM_DRAW', 'DODGE_COUNTER', 'BLOCK_RETENTION', 'NEXT_CHAKRA', 'LOW_HP_CHAKRA', 'LOW_HP_DAMAGE']);

function statusChips(statuses, omit = []) {
  if (!statuses) return '<span class="chip muted">无</span>';
  return Object.entries(statuses)
    .filter(([key, value]) => value && value.stacks && !omit.includes(key) && !HIDDEN_STATUSES.has(key))
    .map(([key, value]) => {
      const attribute = state.uiAttributes[key];
      const numeric = Number(value.value ?? value.stacks ?? 0);
      const duration = value.duration > 0 ? ` (${value.duration})` : '';
      const tip = STATUS_GLOSSARY[key] || key;
      if (attribute) {
        const label = numeric < 0 ? attribute.negative : attribute.positive;
        const sign = numeric > 0 ? '+' : '';
        const unit = attribute.unit || '';
        const harmful = attribute.invert ? numeric > 0 : numeric < 0;
        return `<span class="chip badge ${harmful ? 'bad' : 'good'}"${glossaryAttr(tip)}>${escapeHtml(label)} (${sign}${numeric}${unit})</span>`;
      }
      const label = state.uiLabels[key] || STATUS_LABEL[key] || '未知状态';
      return `<span class="chip badge ${value.debuff ? 'bad' : 'good'}"${glossaryAttr(tip)}>${escapeHtml(label)} x${value.stacks}${duration}</span>`;
    })
    .join('') || '<span class="chip muted">无</span>';
}

function cardMeta(cardValue) {
  return `${TYPE_LABEL[cardValue.type] || cardValue.type} / ${ELEMENT_LABEL[cardValue.element] || cardValue.element || '无'}`;
}

function effectLine(effect) {
  const bits = [effect.action];
  if (effect.value != null) bits.push(String(effect.value));
  if (effect.hits && effect.hits > 1) bits.push(`x${effect.hits}`);
  if (effect.key) bits.push(`[${effect.key}]`);
  if (effect.ignore_block) bits.push('穿甲');
  if (effect.guaranteed_hit) bits.push('必中');
  return bits.join(' ');
}

function detailHtml(cardValue, upgraded, instance = null) {
  if (!cardValue) {
    return '<div class="empty-state">悬停或选择一张手牌查看详情</div>';
  }
  const effects = cardValue.effects || [];
  const lostEyes = state.battle?.player?.lost_eyes ?? state.run?.lost_eyes ?? 0;
  const blocked = cardBlockedByEyes(cardValue, lostEyes);
  const cost = instance?.cost ?? cardValue.cost;
  const affordable = cost <= (state.battle?.player.chakra ?? 0);
  const stateText = blocked ? '眼部状态封印' : affordable ? '可打出' : '查克拉不足';
  return `
    <div class="detail-head">
      <div>
        <h3>${escapeHtml(instance?.name || cardValue.name)}${upgraded ? ' +' : ''}</h3>
        <div class="detail-meta">${escapeHtml(cardMeta(cardValue))} · 费用 ${cost} · ${(cardValue.tags || []).map(escapeHtml).join(' / ') || '无标签'}${instance?.temporary ? ' · 临时牌' : ''}</div>
      </div>
      <span class="chip ${blocked || !affordable ? 'bad' : 'good'}">${stateText}</span>
    </div>
    <div class="detail-body">
      <div class="detail-desc">${escapeHtml(cardValue.description || '')}</div>
      <div class="effective-label">当前引擎实际结算</div>
      ${effects.length ? effects.slice(0, 8).map((effect) => `<span class="effect-line">${escapeHtml(effectLine(effect))}</span>`).join('') : '<span class="effect-line">无直接效果数据</span>'}
      ${(cardValue.keywords || []).length ? `<div class="chips" style="margin-top:6px">${cardValue.keywords.map((key) => `<span class="chip badge"${glossaryAttr(key)}>${escapeHtml(glossaryName(key))}</span>`).join('')}</div>` : ''}
      <div class="play-hint">单击卡牌直接打出 · Enter / 按钮确认</div>
    </div>
  `;
}

function battleCardHtml(handCard, index) {
  const full = card(handCard.id);
  const selected = index === state.selectedCard;
  const lostEyes = state.battle?.player.lost_eyes ?? state.run?.lost_eyes ?? 0;
  const blockedByEyes = cardBlockedByEyes(full, lostEyes);
  const cost = handCard.cost ?? full.cost;
  const playable = handCard.playable ?? (!blockedByEyes && cost <= (state.battle?.player.chakra ?? 0));
  return `
    <button type="button" class="battle-card ${selected ? 'selected' : ''} ${playable ? '' : 'unplayable'}"
      data-card-index="${index}" data-card-tip="${escapeHtml(full.id)}" aria-label="手牌 ${index + 1}: ${escapeHtml(handCard.name || full.name)}">
      <span class="cost">${cost}</span>
      <span class="card-number">${index + 1}</span>
      <span class="card-name">${escapeHtml(handCard.name || full.name)}${handCard.temporary && !(handCard.name || '').includes('(临时)') ? ' · 临时' : ''}</span>
      <span class="card-meta">${escapeHtml(cardMeta(full))}</span>
      <span class="card-tags">${escapeHtml((full.tags || []).join(' '))}</span>
    </button>
  `;
}

function renderProfile() {
  const run = state.run;
  const battle = state.battle;
  if (!run) return '';
  const p = battle?.player;
  const hp = p ? p.hp : run.hp;
  const maxHp = p ? p.max_hp : run.max_hp;
  const lines = [];
  lines.push(`
    <div class="identity">
      <div class="clan">${escapeHtml(routeLabel(run.route))}${run.chaos ? ' / CHAOS' : ''}</div>
      <div class="sub">第 ${run.act} 章 · 第 ${run.layer + 1}/12 层${run.endless ? ` · 无尽第 ${run.endless_floor} 层` : ''}</div>
    </div>
    <div class="hp-line"><span>HP</span>${hpBar(hp, maxHp)}<span>${hp}/${maxHp}</span></div>
  `);
  const lostEyes = p ? p.lost_eyes : run.lost_eyes;
  if (lostEyes > 0 || run.route === 'UCHIHA') {
    lines.push(`<div class="eye-state badge"${glossaryAttr('LOST_EYES')}>
      <span class="k">眼部状态</span><span class="v">${escapeHtml(eyeStateText(lostEyes))}</span>
    </div>`);
  }
  if (p) {
    const phantom = p.statuses?.PHANTOM_EVASION?.value || 0;
    lines.push(`
      <div class="dual-stat">
        <div class="ds-box badge"${glossaryAttr('SHADOW_CLONE')}>
          <span class="ds-label">影分身[实体]</span>
          <span class="ds-value">${p.clones}/${p.clone_cap}</span>
        </div>
        <div class="ds-box phantom badge"${glossaryAttr('PHANTOM_EVASION')}>
          <span class="ds-label">幻影闪避[基础分身]</span>
          <span class="ds-value">${phantom}%</span>
        </div>
      </div>
      <div class="stat-grid">
        <span class="label badge"${glossaryAttr('BLOCK')}>护甲</span><span class="value cyan">${p.block}</span>
        <span class="label">查克拉</span><span class="value cyan">${p.chakra}/${p.max_chakra}</span>
        <span class="label badge"${glossaryAttr('SPEED')}>速度</span><span class="value">${p.speed}</span>
        <span class="label badge"${glossaryAttr('NATURE_ENERGY')}>仙术槽</span><span class="value" style="color:var(--green)">${p.nature_energy}</span>
        <span class="label badge"${glossaryAttr('BIJUU_GAUGE')}>尾兽槽</span><span class="value magenta">${p.bijuu_rage}</span>
        <span class="label badge"${glossaryAttr('BLINDNESS')}>失明度</span><span class="value red">${p.blindness}</span>
        <span class="label">金币</span><span class="value yellow">${run.ryo}</span>
      </div>
      <div class="section-label">状态</div>
      <div class="chips">${statusChips(p.statuses, ['PHANTOM_EVASION'])}</div>
      ${(Number(battle?.next_chakra) > 0 || Number(battle?.pending_meteor) > 0 ||
        Number(battle?.retain_chakra_cap) > 0) ? `<div class="pending-effects">
        ${Number(battle?.next_chakra) > 0 ? `<span class="chip good">下回合 +${Number(battle.next_chakra)} 查克拉</span>` : ''}
        ${Number(battle?.retain_chakra_cap) > 0 ? `<span class="chip good">查克拉保留上限 +${Number(battle.retain_chakra_cap)}</span>` : ''}
        ${Number(battle?.pending_meteor) > 0 ? `<span class="chip bad">延迟陨石 ${Number(battle.pending_meteor)} 伤害</span>` : ''}
      </div>` : ''}
    `);
  } else {
    lines.push(`
      <div class="stat-grid">
        <span class="label">金币</span><span class="value yellow">${run.ryo}</span>
        <span class="label">查克拉恢复</span><span class="value cyan">${run.base_chakra}</span>
        <span class="label">牌组</span><span class="value">${run.deck.length} 张</span>
        <span class="label">难度</span><span class="value magenta">Lv.${run.difficulty}</span>
      </div>
    `);
  }
  lines.push('<div class="section-label">通灵兽</div>');
  if (battle?.summons?.length) {
    lines.push('<ul class="item-list">' + battle.summons.map((summon) =>
      `<li data-card-tip="${escapeHtml(summon.id || '')}"><span>${escapeHtml(summon.name)}</span><span>HP ${summon.hp} / ${summon.duration} 回合</span></li>`).join('') + '</ul>');
  } else {
    lines.push('<div class="chips"><span class="chip muted">无</span></div>');
  }
  lines.push('<div class="section-label">秘卷</div>');
  const scrolls = battle?.scrolls?.length ? battle.scrolls : (run.scrolls || []).map((id) => ({ id, cooldown: 0 }));
  if (scrolls.length) {
    lines.push('<ul class="item-list">' + scrolls.map((scroll) =>
      `<li data-card-tip="${escapeHtml(scroll.id)}"><span>${escapeHtml(card(scroll.id).name)}</span><span>${scroll.cooldown > 0 ? `CD ${scroll.cooldown}` : '就绪'}</span></li>`).join('') + '</ul>');
  } else {
    lines.push('<div class="chips"><span class="chip muted">无</span></div>');
  }
  lines.push('<div class="section-label">秘宝 / 遗物</div>');
  if (run.relics.length) {
    lines.push('<div class="chips">' + run.relics.map((id) =>
      `<span class="chip good badge" data-relic-tip="${escapeHtml(id)}">${escapeHtml(relic(id).name)}</span>`).join('') + '</div>');
  } else {
    lines.push('<div class="chips"><span class="chip muted">无</span></div>');
  }
  lines.push(`<div class="section-label">牌组</div>
    <div class="item-list"><button type="button" class="mini-link" data-act="deck">查看完整牌组 (${run.deck.length} 张) / D</button></div>`);
  return lines.join('');
}

function enemyPanel() {
  const battle = state.battle;
  if (!battle) return '';
  const enemy = battle.enemy;
  const ai = battle.enemy_ai || {};
  const mechanics = [];
  if (ai.stage) mechanics.push(['阶段', ai.stage, '', '']);
  if (ai.mirror_shield > 0) mechanics.push(['冰镜护盾', `${ai.mirror_shield} / 3 面`, 'hot', 'ICE_MIRRORS']);
  if (ai.izanagi_left > 0) mechanics.push(['写轮眼计数', `${ai.izanagi_left} / 5`, 'hot', 'IZANAGI']);
  if (ai.space) mechanics.push(['空间', ai.space, 'hot', 'KAGUYA_DIMENSION']);
  if (ai.reflecting) mechanics.push(['神罗天征', '弹反窗口', 'hot', 'SHINRA_REFLECT']);
  if (ai.intangible) mechanics.push(['神威', '虚化中', 'hot', 'INTANGIBLE']);
  if (!mechanics.length) mechanics.push(['Boss 机制', '无', '', '']);
  const intentText = ai.intent_desc || ai.intent || ai.last_skill || '未知';
  const lastAction = ai.last_enemy_action || ai.last_skill || '—';
  const passiveName = ai.passive_name || '无';
  const passiveDesc = ai.passive_desc || '无';
  const passiveKey = /冰镜|魔镜/.test(passiveDesc + passiveName) ? 'ICE_MIRRORS'
    : /伊邪那岐/.test(passiveDesc + passiveName) ? 'IZANAGI'
      : /神罗|弹反/.test(passiveDesc + passiveName) ? 'SHINRA_REFLECT'
        : /空间|天之御中/.test(passiveDesc + passiveName) ? 'KAGUYA_DIMENSION'
          : /虚化|神威/.test(passiveDesc + passiveName) ? 'INTANGIBLE' : '';
  return `
    <h2 class="panel-title">敌方 <span class="muted">${escapeHtml(ai.kind || '')}</span></h2>
    <div class="identity">
      <div class="clan" style="color:var(--red)">${escapeHtml(enemy.name)}</div>
      <div class="sub">${ai.stage ? escapeHtml(ai.stage) : '常规形态'}</div>
    </div>
    <div class="hp-line"><span>HP</span>${hpBar(enemy.hp, enemy.max_hp)}<span>${enemy.hp}/${enemy.max_hp}</span></div>
    <div class="stat-grid">
      <span class="label badge"${glossaryAttr('BLOCK')}>护甲</span><span class="value cyan">${enemy.block}</span>
      <span class="label badge"${glossaryAttr('SPEED')}>速度</span><span class="value">${enemy.speed}</span>
      <span class="label">闪避</span><span class="value">${Math.round((enemy.dodge || 0) * 100)}%</span>
      <span class="label">上次行动</span><span class="value badge" data-tip-title="刚执行完的动作" data-tip="${escapeHtml(lastAction)}">${escapeHtml(ai.last_skill || '—')}</span>
    </div>
    <div class="last-action-line badge" data-tip-title="刚执行完的动作" data-tip="${escapeHtml(lastAction)}">${escapeHtml(lastAction)}</div>
    <div class="passive-box badge"${glossaryAttr(passiveKey)} data-tip-title="敌方被动" data-tip="${escapeHtml(passiveDesc)}">
      <span class="k">被动 · ${escapeHtml(passiveName)}</span>
      <span class="v">${escapeHtml(passiveDesc)}</span>
    </div>
    <div class="intent-box badge" data-tip-title="下回合意图" data-tip="${escapeHtml(intentText)}">
      <div class="label">下回合意图</div>
      <div class="value">${escapeHtml(intentText)}</div>
    </div>
    <div class="section-label">${ai.kind === 'BOSS' ? 'Boss 机制' : '特殊机制'}</div>
    <div class="mechanic-grid">
      ${mechanics.map(([key, value, hot, glossary]) => `<div class="mechanic ${hot} badge"${glossaryAttr(glossary)}><span class="k">${escapeHtml(key)}</span><span class="v">${escapeHtml(value)}</span></div>`).join('')}
    </div>
    <div class="section-label">异常状态</div>
    <div class="chips">${statusChips(enemy.statuses)}</div>
  `;
}

function logClass(entry) {
  if (/DAMAGE|VOLLEY/.test(entry)) return 'damage';
  if (/HEAL|REVIVE|CHEAT_DEATH/.test(entry)) return 'heal';
  if (/BLOCK|ICE_MIRRORS/.test(entry)) return 'block';
  if (/DODGE|INTANGIBLE|REFLECT/.test(entry)) return 'dodge';
  if (/CARD_PLAY|SUMMON|STATUS/.test(entry)) return 'card';
  return 'system';
}

function renderBattle() {
  const battle = state.battle;
  if (!battle) {
    renderMap();
    return;
  }
  state.selectedCard = Math.max(0, Math.min(state.selectedCard, battle.hand.length - 1));
  const selectedHand = battle.hand[state.selectedCard];
  const full = selectedHand ? card(selectedHand.id) : null;
  const upgraded = selectedHand && (state.run.upgraded_ids || []).includes(selectedHand.id);
  dom.gameView.classList.remove('hidden');
  dom.menuView.classList.add('hidden');
  dom.gameLayout.className = 'game-layout battle';
  dom.gameLayout.innerHTML = `
    <aside class="panel player-panel">
      <h2 class="panel-title">我方 <span class="muted">${escapeHtml(routeLabel(state.run.route))}</span></h2>
      ${renderProfile()}
    </aside>
    <section class="center-panel">
      <div class="hand-panel">
        <div class="panel-heading">
          <div><h2>手牌</h2><p>悬停预览 · 单击打出 / 1-9 选中 / Enter 打出</p></div>
          <span class="chip cyan">查克拉 ${battle.player.chakra}/${battle.player.max_chakra}</span>
        </div>
        <div id="handGrid" class="hand-grid">${battle.hand.map((hand, index) => battleCardHtml(hand, index)).join('')}</div>
      </div>
      <div class="detail-panel">
        <div id="cardDetail">${detailHtml(full, upgraded, selectedHand)}</div>
        <div class="action-bar">
          <button type="button" class="action-button primary" data-act="play" data-tip="打出当前选中的手牌" ${battle.hand.length ? '' : 'disabled'}>打出选中 <kbd>Enter</kbd></button>
          <button type="button" class="action-button cyan" data-act="scroll" data-tip="打开秘卷列表，消耗 0 查克拉">使用秘卷 <kbd>S</kbd></button>
          <button type="button" class="action-button warning" data-act="end-turn" data-tip="结束本回合，敌人随后行动">结束回合 <kbd>E</kbd></button>
        </div>
      </div>
      <div class="log-panel">
        <h2 class="panel-title">战斗日志 <span class="muted">滚轮浏览</span></h2>
        <div id="battleLog" class="battle-log">
          ${(battle.log || []).slice(-100).map((entry) => `<span class="log-entry ${logClass(entry)}">${escapeHtml(entry)}</span>`).join('') || '<span class="log-entry system">暂无记录</span>'}
        </div>
      </div>
    </section>
    <aside class="panel enemy-panel">${enemyPanel()}</aside>
  `;
  const log = $('battleLog');
  if (log) log.scrollTop = log.scrollHeight;
}

function mapTrackHtml(run) {
  return (run.map || []).map((layer, index) => {
    const first = layer && layer[0];
    const kind = first ? first.kind : 'COMBAT';
    const active = index === run.layer ? 'active' : '';
    const boss = kind === 'BOSS' ? 'boss' : '';
    const enemy = first && first.enemy_id ? first.enemy_id : '';
    const title = NODE_LABEL[kind] || kind;
    return `<div class="map-step ${active} ${boss}" title="${escapeHtml(title)}">
      <span class="step-no">L${String(index + 1).padStart(2, '0')}</span>
      <span class="step-kind">${escapeHtml(NODE_MARK[kind] || '[?]')}</span>
      <span class="step-enemy">${escapeHtml(enemy)}</span>
    </div>`;
  }).join('');
}

function selectedNode() {
  if (!state.run) return null;
  return state.run.current_nodes.find((node) => node.id === state.selectedNode) || state.run.current_nodes[0] || null;
}

function renderMap() {
  const run = state.run;
  if (!run) return;
  const node = selectedNode();
  if (node) state.selectedNode = node.id;
  dom.gameView.classList.remove('hidden');
  dom.menuView.classList.add('hidden');
  dom.gameLayout.className = 'game-layout two-col';
  dom.gameLayout.innerHTML = `
    <aside class="panel player-panel">
      <h2 class="panel-title">玩家档案 <span class="muted">${escapeHtml(routeLabel(run.route))}</span></h2>
      ${renderProfile()}
    </aside>
    <section class="panel map-view">
      <div class="panel-heading">
        <div><h2>第 ${run.act} 章 · 第 ${run.layer + 1}/12 层</h2><p>选择下一条路。悬停节点查看敌人信息，点击 / Enter 进入。</p></div>
        <span class="chip yellow">金币 ${run.ryo}</span>
      </div>
      <div class="map-legend">
        <span><b>[战]</b> 战斗</span><span><b>[精]</b> 精英</span><span><b>[营]</b> 营地</span>
        <span><b>[店]</b> 商店</span><span><b>[遇]</b> 奇遇</span><span><b>[王]</b> Boss</span>
      </div>
      <div class="map-track">${mapTrackHtml(run)}</div>
      <div>
        <div class="section-label">当前可选节点</div>
        <div class="node-grid">
          ${run.current_nodes.map((item) => `<button type="button" class="node-card ${item.kind === 'BOSS' ? 'boss' : ''} ${item.id === state.selectedNode ? 'selected' : ''}" data-node-id="${escapeHtml(item.id)}" data-tip-title="节点预览" data-tip="${escapeHtml(NODE_LABEL[item.kind] || item.label)}${item.enemy_id ? ` · 敌人 ${escapeHtml(item.enemy_id)}` : ''}">
            <span class="n-kind">${escapeHtml(NODE_MARK[item.kind] || '[?]')} ${escapeHtml(NODE_LABEL[item.kind] || item.label)}</span>
            <span class="n-title">${escapeHtml(item.label || NODE_LABEL[item.kind] || '')}</span>
            <span class="n-enemy">${escapeHtml(item.enemy_id || '')}</span>
          </button>`).join('')}
        </div>
      </div>
      <div id="nodeDetail">${nodeDetailHtml(node)}</div>
      <div class="menu-actions">
        <button type="button" class="action-button primary" data-act="enter-node" data-tip="进入当前选中的地图节点">进入节点 <kbd>Enter</kbd></button>
        <button type="button" class="action-button" data-act="save" data-tip="将当前战役保存到本地存档槽">保存进度</button>
        <button type="button" class="action-button" data-act="menu" data-tip="返回主菜单，当前战役仍保留">返回主菜单</button>
      </div>
      <div class="footer-hint">方向键选择节点 · 点击节点进入 · 1-9 选牌在战斗中生效 · D 查看卡组 · ? 帮助</div>
    </section>
  `;
}

function itemTipAttrs(item) {
  if (!item || item.kind === 'REMOVE') return '';
  if (item.kind === 'EYE') {
    return ' data-tip-title="眼部服务" data-tip="移植备用写轮眼：恢复 1 只已废眼睛，价格 120 两。休息、净化与 R12 均不能恢复废眼。"';
  }
  if (item.kind === 'RELIC') return ` data-relic-tip="${escapeHtml(item.id)}"`;
  return ` data-card-tip="${escapeHtml(item.id)}"`;
}

function cardBlockedByEyes(cardValue, lostEyes) {
  if (!cardValue) return false;
  if (lostEyes >= 2) {
    if (cardValue.id === 'UC59' || cardValue.id === 'UC73') return false;
    const tags = cardValue.tags || [];
    if (tags.includes('SUSANOO') || tags.includes('RINNEGAN') || tags.includes('TAIJUTSU') ||
        tags.includes('FIRE') || tags.includes('LIGHTNING')) return false;
    return tags.includes('DOUJUTSU') || tags.includes('SHARINGAN') || tags.includes('MANGEKYO') ||
      cardValue.id === 'UC57' || cardValue.id === 'UC58';
  }
  if (lostEyes === 1) return cardValue.id === 'UC61' || cardValue.id === 'UC54';
  return false;
}

function eyeStateText(lostEyes) {
  if (lostEyes >= 2) return '双目失明 (2/2)';
  if (lostEyes === 1) return '独眼 (1/2已盲)';
  return '双眼完好 (2/2)';
}

function nodeDetailHtml(node) {
  if (!node) return '';
  return `<div class="detail-panel">
    <div class="detail-head"><div><h3>${escapeHtml(NODE_LABEL[node.kind] || node.label)}</h3>
    <div class="detail-meta">${node.enemy_id ? `敌人：${escapeHtml(node.enemy_id)}` : '非战斗节点'}</div></div></div>
    <div class="detail-body">${node.kind === 'BOSS' ? '章节宿命决战。击败后进入下一章或结算。' : '点击下方按钮进入该节点。'}</div>
  </div>`;
}

function pendingHeader(title, subtitle) {
  return `<div class="panel-heading"><div><h2>${title}</h2><p>${subtitle}</p></div><span class="chip yellow">金币 ${state.run.ryo}</span></div>`;
}

function renderRewards() {
  const pending = state.run.pending;
  dom.gameView.classList.remove('hidden');
  dom.menuView.classList.add('hidden');
  dom.gameLayout.className = 'game-layout two-col';
  dom.gameLayout.innerHTML = `
    <aside class="panel player-panel"><h2 class="panel-title">玩家档案</h2>${renderProfile()}</aside>
    <section class="panel pending-view">
      ${pendingHeader('战斗胜利', `获得 ${pending.gold} 金币。选择一张卡牌，或跳过。`)}
      ${pending.relic ? `<div class="chips"><span class="chip good">秘宝：${escapeHtml(relic(pending.relic).name)}</span>${pending.scroll ? `<span class="chip good">秘卷：${escapeHtml(card(pending.scroll).name)}</span>` : ''}</div>` : ''}
      <div class="reward-grid">
        ${pending.cards.map((id) => {
          const full = card(id);
          return `<button type="button" class="reward-card" data-act="reward" data-card-id="${escapeHtml(id)}" data-card-tip="${escapeHtml(id)}">
            <span class="r-name">${escapeHtml(full.name)}</span>
            <span class="r-meta">费用 ${full.cost} · ${escapeHtml(cardMeta(full))}</span>
            <span class="r-desc">${escapeHtml((full.tags || []).join(' / '))}</span>
          </button>`;
        }).join('')}
      </div>
      <div class="menu-actions"><button type="button" class="action-button" data-act="skip-reward">放弃卡牌奖励</button></div>
    </section>
  `;
}

function renderRest() {
  const pending = state.run.pending;
  const action = state.restAction;
  let body = '';
  if (!action) {
    body = `<div class="choice-grid">${pending.options.map((option) => `<button type="button" class="choice-card" data-act="rest" data-rest="${escapeHtml(option.id)}" ${option.available === false ? 'disabled' : ''}>
      <span class="c-label">${escapeHtml(option.label)}</span>
      <span class="c-desc">${escapeHtml(option.description || '')}</span>
      ${option.available === false ? '<span class="c-price">本章已使用</span>' : ''}
    </button>`).join('')}</div>`;
  } else if (action === 'REFINE' || action === 'PURIFY') {
    body = `<div class="deck-grid">${state.run.deck.map((item) => `<button type="button" class="deck-card ${state.restTarget === item.uid ? 'selected' : ''}" data-act="rest-card" data-uid="${escapeHtml(item.uid)}" data-card-tip="${escapeHtml(item.card_id)}">
      <div class="d-name">${escapeHtml(card(item.card_id).name)}${item.upgraded ? ' +' : ''}</div>
      <div class="d-meta">${escapeHtml(cardMeta(card(item.card_id)))}</div>
    </button>`).join('')}</div>
    <div class="menu-actions">
      <button type="button" class="action-button primary" data-act="rest-confirm" ${state.restTarget ? '' : 'disabled'}>确认${action === 'REFINE' ? '升级' : '移除'}</button>
      <button type="button" class="action-button" data-act="rest-cancel">返回</button>
    </div>`;
  } else if (action === 'TRAIN') {
    body = `<div class="choice-grid">
      <button type="button" class="choice-card" data-act="rest-choice" data-choice="HP"><span class="c-label">最大 HP +10</span><span class="c-desc">立即提升最大生命并回复 10 HP。</span></button>
      <button type="button" class="choice-card" data-act="rest-choice" data-choice="CHAKRA"><span class="c-label">首回合查克拉 +1</span><span class="c-desc">永久提升每回合基础查克拉上限。</span></button>
    </div>`;
  }
  dom.gameView.classList.remove('hidden');
  dom.menuView.classList.add('hidden');
  dom.gameLayout.className = 'game-layout two-col';
  dom.gameLayout.innerHTML = `
    <aside class="panel player-panel"><h2 class="panel-title">玩家档案</h2>${renderProfile()}</aside>
    <section class="panel pending-view">
      ${pendingHeader('休息营地 / 修行点', '选择 1 项执行。')}
      ${body}
    </section>
  `;
}

function renderShop() {
  const pending = state.run.pending;
  dom.gameView.classList.remove('hidden');
  dom.menuView.classList.add('hidden');
  dom.gameLayout.className = 'game-layout two-col';
  dom.gameLayout.innerHTML = `
    <aside class="panel player-panel"><h2 class="panel-title">玩家档案</h2>${renderProfile()}</aside>
    <section class="panel pending-view">
      ${pendingHeader('黑市 / 一乐拉面', '购买后货架刷新；离开后结束节点。')}
      <div class="choice-grid">
        ${pending.stock.map((item) => `<button type="button" class="choice-card" data-act="shop-buy" data-item-id="${escapeHtml(item.id)}"${itemTipAttrs(item)}>
          <span class="c-label">${escapeHtml(item.name)}</span>
          <span class="c-desc">${item.kind === 'EYE' ? '恢复 1 只已废眼睛' : escapeHtml(item.kind)}</span>
          <span class="c-price">${item.price} 两</span>
        </button>`).join('')}
      </div>
      <div class="menu-actions"><button type="button" class="action-button" data-act="leave-shop">离开商店</button></div>
    </section>
  `;
}

function renderEvent() {
  const pending = state.run.pending;
  const event = pending.event;
  dom.gameView.classList.remove('hidden');
  dom.menuView.classList.add('hidden');
  dom.gameLayout.className = 'game-layout two-col';
  dom.gameLayout.innerHTML = `
    <aside class="panel player-panel"><h2 class="panel-title">玩家档案</h2>${renderProfile()}</aside>
    <section class="panel pending-view">
      ${pendingHeader(`奇遇 · ${escapeHtml(event.name)}`, escapeHtml(event.text || '做出你的选择。'))}
      <div class="choice-grid">
        ${event.options.map((option) => `<button type="button" class="choice-card" data-act="event" data-option-id="${escapeHtml(option.id)}">
          <span class="c-label">${escapeHtml(option.label)}</span>
          <span class="c-desc">${escapeHtml(option.description || '')}</span>
        </button>`).join('')}
      </div>
    </section>
  `;
}

function renderEnd() {
  const run = state.run;
  dom.gameView.classList.remove('hidden');
  dom.menuView.classList.add('hidden');
  dom.gameLayout.className = 'game-layout two-col';
  dom.gameLayout.innerHTML = `
    <aside class="panel player-panel"><h2 class="panel-title">玩家档案</h2>${renderProfile()}</aside>
    <section class="panel pending-view">
      <div class="panel-heading">
        <div><h2>${run.victory ? '通 关' : '战 败'}</h2><p>${run.victory ? '六道混血模式已解锁（首次通关）。' : '本次轮回结束。'}</p></div>
      </div>
      <div class="stat-grid">
        <span class="label">路线</span><span class="value cyan">${escapeHtml(routeLabel(run.route))}</span>
        <span class="label">难度</span><span class="value magenta">Lv.${run.difficulty}</span>
        <span class="label">牌组</span><span class="value">${run.deck.length} 张</span>
        <span class="label">秘宝</span><span class="value yellow">${run.relics.length}</span>
      </div>
      <div class="menu-actions">
        ${run.victory ? '<button type="button" class="action-button primary" data-act="endless-after">进入无尽轮回塔</button>' : ''}
        ${run.victory ? '<button type="button" class="action-button" data-act="save-after">保存通关档</button>' : ''}
        <button type="button" class="action-button" data-act="menu">返回主菜单</button>
      </div>
    </section>
  `;
}

function renderMenu() {
  const health = state.health || { cards: 0, enemies: 0, chaos_unlocked: false };
  const routes = [
    { id: 'UZUMAKI', name: '漩涡一族', desc: '影分身 / 螺旋丸 / 飞雷神 / 仙术' },
    { id: 'UCHIHA', name: '宇智波一族', desc: '火遁 / 写轮眼 / 须佐能乎 / 轮回眼' },
    { id: 'CHAOS', name: '六道混血', desc: '漩涡 + 宇智波混合卡池', locked: !health.chaos_unlocked },
  ];
  const completed = state.saves.filter((save) => save.victory);
  dom.gameView.classList.add('hidden');
  dom.menuView.classList.remove('hidden');
  dom.menuView.className = 'view menu-view';
  dom.menuView.innerHTML = `
    <div class="menu-hero">
      <section class="hero-card">
        <div class="eyebrow" style="color:var(--cyan-soft);font-size:10px;letter-spacing:.18em">NARUTO / ROGUELIKE</div>
        <h2>忍界轮回</h2>
        <p class="lead">四阶段剧情、12 层分支地图、232 张卡牌、影分身/飞雷神/瞳术/尾兽构筑。<br>选择血脉，踏入下一场宿命。</p>
        <div class="hero-stats">
          <div class="hero-stat">卡池<strong>${health.cards}</strong></div>
          <div class="hero-stat">敌人<strong>${health.enemies}</strong></div>
          <div class="hero-stat">Chaos<strong>${health.chaos_unlocked ? '解锁' : '未解锁'}</strong></div>
        </div>
      </section>
      <section class="hero-card">
        <div class="menu-section">
          <h3>选择宗族</h3>
          <div class="route-grid">
            ${routes.map((route) => `<button type="button" class="route-card ${state.menuRoute === route.id ? 'selected' : ''} ${route.locked ? 'locked' : ''}" data-act="route" data-route="${route.id}" ${route.locked ? 'disabled' : ''}>
              <span class="r-name">${route.name}</span><span class="r-desc">${route.desc}${route.locked ? ' / 通关一次后解锁' : ''}</span>
            </button>`).join('')}
          </div>
        </div>
        <div class="menu-section">
          <h3>难度</h3>
          <div class="difficulty-row">
            <select id="difficultySelect" aria-label="难度">${DIFFICULTY_NOTE.map((note, index) => `<option value="${index}" ${index === state.menuDifficulty ? 'selected' : ''}>Lv.${index} · ${note}</option>`).join('')}</select>
            <button type="button" class="action-button primary" data-act="new-run">开始新轮回</button>
          </div>
        </div>
        <div class="menu-section">
          <h3>读档</h3>
          ${state.saves.length ? `<div class="save-list">${state.saves.map((save) => `<div class="save-row"><div><div class="save-title">${escapeHtml(save.slot)}</div><div class="save-meta">${escapeHtml(routeLabel(save.route))} Lv.${save.difficulty} · 第 ${save.act} 章 · ${save.hp}/${save.max_hp} HP${save.victory ? ' · 通关' : ''}</div></div><div class="menu-actions"><button type="button" class="small-button" data-act="load-save" data-slot="${escapeHtml(save.slot)}" style="margin:0">读取</button>${save.victory ? `<button type="button" class="small-button" data-act="endless-save" data-slot="${escapeHtml(save.slot)}" style="margin:0">无尽</button>` : ''}</div></div>`).join('')}</div>` : '<div class="empty-state">暂无存档</div>'}
        </div>
      </section>
    </div>
    <div class="footer-hint">快捷键：D 卡组 · ? 帮助 · 战斗中 1-9 选牌 / Enter 打出 / E 结束回合 / S 秘卷</div>
  `;
  const select = $('difficultySelect');
  if (select) {
    select.value = String(state.menuDifficulty);
    select.addEventListener('change', () => {
      state.menuDifficulty = Number(select.value);
    });
  }
}

function updateHeader() {
  const run = state.run;
  const battle = state.battle;
  const stats = dom.runStats;
  if (!run) {
    stats.innerHTML = '<span class="stat-muted">等待开始 · 本地离线运行</span>';
    dom.deckButton.disabled = true;
    dom.menuButton.disabled = true;
    return;
  }
  const turn = battle ? `回合 ${battle.turn}` : `第 ${run.layer + 1}/12 层`;
  stats.innerHTML = `
    <span>第 <strong>${run.act}</strong> 章</span>
    <span>${turn}</span>
    <span>金币 <strong class="accent">${run.ryo}</strong></span>
    <span>难度 <strong>Lv.${run.difficulty}</strong></span>
    <span>${run.chaos ? 'CHAOS' : escapeHtml(routeLabel(run.route))}</span>
  `;
  dom.deckButton.disabled = false;
  dom.menuButton.disabled = false;
}

function render() {
  hideTooltip();
  updateHeader();
  if (!state.run) {
    dom.gameView.classList.add('hidden');
    dom.menuView.classList.remove('hidden');
    renderMenu();
    return;
  }
  dom.menuView.classList.add('hidden');
  if (state.run.game_over || state.run.victory) {
    renderEnd();
  } else if (state.battle) {
    renderBattle();
  } else if (state.run.pending) {
    const type = state.run.pending.type;
    if (type === 'REWARDS') renderRewards();
    else if (type === 'REST') renderRest();
    else if (type === 'SHOP') renderShop();
    else if (type === 'EVENT') renderEvent();
    else renderMap();
  } else {
    renderMap();
  }
}

async function api(path, options = {}) {
  const response = await fetch(`/api${path}`, {
    method: options.method || 'GET',
    headers: options.body === undefined ? undefined : { 'Content-Type': 'application/json' },
    body: options.body === undefined ? undefined : JSON.stringify(options.body),
  });
  let payload = null;
  const text = await response.text();
  if (text) {
    try { payload = JSON.parse(text); } catch { payload = { detail: text }; }
  }
  if (!response.ok) {
    const detail = payload?.detail || payload?.error || `HTTP ${response.status}`;
    throw new Error(typeof detail === 'string' ? detail : JSON.stringify(detail));
  }
  return payload;
}

function toast(message, error = false) {
  dom.toast.textContent = message;
  dom.toast.className = `toast ${error ? 'error' : ''}`;
  clearTimeout(toast.timer);
  toast.timer = setTimeout(() => dom.toast.classList.add('hidden'), 4200);
}

async function runAction(action) {
  if (state.busy) return;
  state.busy = true;
  try {
    await action();
  } catch (error) {
    toast(error.message || String(error), true);
  } finally {
    state.busy = false;
  }
}

async function refreshRun() {
  if (!state.run) return;
  state.run = await api(`/runs/${encodeURIComponent(state.run.run_id)}`);
  state.battle = state.run.battle_active
    ? await api(`/runs/${encodeURIComponent(state.run.run_id)}/battle`)
    : null;
  if (!state.battle) state.selectedCard = 0;
  render();
}

async function loadRun(runId) {
  state.run = await api(`/runs/${encodeURIComponent(runId)}`);
  state.battle = state.run.battle_active ? await api(`/runs/${encodeURIComponent(runId)}/battle`) : null;
  state.selectedCard = 0;
  state.selectedNode = state.run.current_nodes?.[0]?.id || null;
  render();
}

async function restoreOrMenu() {
  const runs = await api('/runs');
  const active = runs.find((run) => !run.game_over) || runs[0];
  if (!active) {
    renderMenu();
    return;
  }
  await loadRun(active.run_id);
}

async function showMenu() {
  state.run = null;
  state.battle = null;
  state.menuRoute = 'UZUMAKI';
  state.menuDifficulty = 0;
  state.selectedCard = 0;
  state.selectedNode = null;
  updateHeader();
  state.saves = await api('/saves');
  renderMenu();
}

async function startNewRun() {
  const run = await api('/runs', {
    method: 'POST',
    body: {
      route: state.menuRoute,
      difficulty: state.menuDifficulty,
      chaos: state.menuRoute === 'CHAOS',
    },
  });
  await loadRun(run.run_id);
}

function selectCard(index) {
  if (!state.battle || index < 0 || index >= state.battle.hand.length) return;
  state.selectedCard = index;
  document.querySelectorAll('.battle-card').forEach((element) => {
    element.classList.toggle('selected', Number(element.dataset.cardIndex) === index);
  });
  const hand = state.battle.hand[index];
  const detail = $('cardDetail');
  if (detail && hand) {
    detail.innerHTML = detailHtml(card(hand.id), (state.run.upgraded_ids || []).includes(hand.id), hand);
  }
}

function previewCard(index) {
  if (!state.battle || index < 0 || index >= state.battle.hand.length) return;
  const hand = state.battle.hand[index];
  const detail = $('cardDetail');
  if (detail) detail.innerHTML = detailHtml(card(hand.id), (state.run.upgraded_ids || []).includes(hand.id), hand);
}

function restoreSelectedDetail() {
  if (!state.battle) return;
  const hand = state.battle.hand[state.selectedCard];
  const detail = $('cardDetail');
  if (detail) detail.innerHTML = detailHtml(hand ? card(hand.id) : null,
    hand ? (state.run.upgraded_ids || []).includes(hand.id) : false, hand);
}

async function playSelected() {
  if (!state.battle) return;
  const hand = state.battle.hand[state.selectedCard];
  if (!hand) return;
  const lostEyes = state.battle.player?.lost_eyes ?? state.run?.lost_eyes ?? 0;
  if (cardBlockedByEyes(card(hand.id), lostEyes)) {
    throw new Error('眼部状态封印：该瞳术/写轮眼卡牌当前无法打出');
  }
  const result = await api(`/runs/${encodeURIComponent(state.run.run_id)}/battle/play`, {
    method: 'POST',
    body: {
      card_id: hand.id,
      instance_id: hand.instance_id,
      hand_index: state.selectedCard,
      target: 'ENEMY',
    },
  });
  if (!result.ok) throw new Error(result.error || '出牌失败');
  await refreshRun();
}

async function endTurn() {
  if (!state.battle) return;
  await api(`/runs/${encodeURIComponent(state.run.run_id)}/battle/end-turn`, { method: 'POST', body: {} });
  await refreshRun();
}

async function useScroll(id) {
  await api(`/runs/${encodeURIComponent(state.run.run_id)}/battle/scroll`, { method: 'POST', body: { card_id: id } });
  closeModal();
  await refreshRun();
}

async function chooseNode(nodeId) {
  await api(`/runs/${encodeURIComponent(state.run.run_id)}/node`, {
    method: 'POST',
    body: { node_id: nodeId },
  });
  await refreshRun();
}

async function claimReward(cardId) {
  await api(`/runs/${encodeURIComponent(state.run.run_id)}/reward`, {
    method: 'POST',
    body: { card_id: cardId || null },
  });
  await refreshRun();
}

async function restAction(action, targetUid = null, choice = null) {
  await api(`/runs/${encodeURIComponent(state.run.run_id)}/rest`, {
    method: 'POST',
    body: { action, target_uid: targetUid, choice },
  });
  state.restAction = null;
  state.restTarget = null;
  await refreshRun();
}

async function shopBuy(itemId) {
  await api(`/runs/${encodeURIComponent(state.run.run_id)}/shop/buy`, {
    method: 'POST',
    body: { item_id: itemId },
  });
  await refreshRun();
}

async function leaveShop() {
  await api(`/runs/${encodeURIComponent(state.run.run_id)}/shop/leave`, { method: 'POST', body: {} });
  await refreshRun();
}

async function resolveEvent(optionId) {
  await api(`/runs/${encodeURIComponent(state.run.run_id)}/event`, {
    method: 'POST',
    body: { option_id: optionId },
  });
  await refreshRun();
}

async function saveRun() {
  await api(`/runs/${encodeURIComponent(state.run.run_id)}/save`, {
    method: 'POST',
    body: { slot: `web-${state.run.run_id.slice(0, 8)}` },
  });
  state.saves = await api('/saves');
  toast('进度已保存');
}

async function startEndless(runId) {
  const run = await api(`/runs/${encodeURIComponent(runId)}/endless`, { method: 'POST', body: {} });
  await loadRun(run.run_id);
}

function openModal(title, body) {
  hideTooltip();
  state.modal = title;
  dom.modalRoot.classList.remove('hidden');
  dom.modalRoot.innerHTML = `<div class="modal" role="document">
    <div class="modal-head"><h2>${escapeHtml(title)}</h2><button type="button" class="ghost-button" data-act="close-modal">关闭</button></div>
    <div class="modal-body">${body}</div>
  </div>`;
}

function closeModal() {
  state.modal = null;
  dom.modalRoot.classList.add('hidden');
  dom.modalRoot.innerHTML = '';
}

function openDeck() {
  if (!state.run) return;
  const cards = state.run.deck.map((item) => {
    const full = card(item.card_id);
    return `<div class="deck-card" data-card-tip="${escapeHtml(full.id)}"><div class="d-name">${escapeHtml(full.name)}${item.upgraded ? ' +' : ''}</div>
      <div class="d-meta">费 ${full.cost} · ${escapeHtml(cardMeta(full))} · ${escapeHtml((full.tags || []).join(' '))}</div></div>`;
  }).join('');
  openModal('卡组详情', `<div class="chips" style="margin-bottom:12px"><span class="chip cyan">${state.run.deck.length} 张</span></div><div class="deck-grid">${cards}</div>`);
}

function openHelp() {
  openModal('帮助', `<div class="help-columns">
    <div class="help-block">
      <strong>战斗操作</strong><br>
      <kbd>1-9</kbd> 选择手牌<br>
      <kbd>Enter</kbd> 打出选中 / 确认<br>
      <kbd>E</kbd> 结束回合<br>
      <kbd>S</kbd> 秘卷选择<br>
      <kbd>D</kbd> 卡组详情<br>
      <kbd>G</kbd> 词条图鉴<br>
      <kbd>?</kbd> 本帮助<br>
    </div>
    <div class="help-block">
      <strong>鼠标操作</strong><br>
      悬停卡牌 / 节点查看预览<br>
      单击卡牌打出 / 节点进入<br>
      点击按钮立即执行<br><br>
      <strong>本地运行</strong><br>
      页面与 FastAPI 均为 127.0.0.1，关闭终端自动清理后端。
    </div>
  </div>`);
}

function glossaryTooltipHtml(key) {
  const entry = glossaryEntry(key);
  if (!entry) return '';
  return `<div class="tip-title">${escapeHtml(entry.name)}</div>
    <div class="tip-desc">${escapeHtml(entry.description)}</div>
    <div class="tip-keywords"><span class="tip-kw">${escapeHtml(entry.key)}</span></div>`;
}

function cardTooltipHtml(id) {
  const full = card(id);
  if (!full) return '';
  const keywords = (full.keywords || []).map(glossaryEntry).filter(Boolean);
  return `<div class="tip-title">${escapeHtml(full.name)}</div>
    <div class="tip-keywords" style="border-top:0;padding-top:0;margin-top:0">费 ${full.cost} · ${escapeHtml(cardMeta(full))}</div>
    <div class="tip-desc">${escapeHtml(full.description || '暂无标准简介')}</div>
    <div class="tip-keywords"><span class="tip-kw">当前引擎：${escapeHtml((full.effects || []).map(effectLine).join(' / ') || '无直接效果')}</span></div>
    ${keywords.length ? `<div class="tip-keywords">${keywords.map((entry) => `<span class="tip-kw"><strong>${escapeHtml(entry.name)}</strong><br>${escapeHtml(entry.description)}</span>`).join('')}</div>` : ''}`;
}

function relicTooltipHtml(id) {
  const item = relic(id);
  return `<div class="tip-title">${escapeHtml(item.name)}</div>
    <div class="tip-keywords" style="border-top:0;padding-top:0;margin-top:0">${escapeHtml(item.rarity || '')}</div>
    <div class="tip-desc">${escapeHtml(item.description || '暂无描述')}</div>`;
}

function textTooltipHtml(title, text) {
  return `<div class="tip-title">${escapeHtml(title || '说明')}</div><div class="tip-desc">${escapeHtml(text || '')}</div>`;
}

function tooltipFor(target) {
  if (!target) return '';
  if (target.dataset.cardTip) return cardTooltipHtml(target.dataset.cardTip);
  if (target.dataset.relicTip) return relicTooltipHtml(target.dataset.relicTip);
  if (target.dataset.tip) return textTooltipHtml(target.dataset.tipTitle || '说明', target.dataset.tip);
  if (target.dataset.glossary) return glossaryTooltipHtml(target.dataset.glossary);
  return '';
}

function positionTooltip(x, y) {
  const tip = dom.tooltip;
  if (!tip || tip.classList.contains('hidden')) return;
  const rect = tip.getBoundingClientRect();
  const gap = 14;
  let left = x + gap;
  let top = y + gap;
  if (left + rect.width > window.innerWidth - 8) left = x - rect.width - gap;
  if (top + rect.height > window.innerHeight - 8) top = y - rect.height - gap;
  tip.style.left = `${Math.max(8, Math.min(left, window.innerWidth - rect.width - 8))}px`;
  tip.style.top = `${Math.max(8, Math.min(top, window.innerHeight - rect.height - 8))}px`;
}

function showTooltip(target, x, y) {
  const html = tooltipFor(target);
  if (!html) return;
  state.tooltipTarget = target;
  dom.tooltip.innerHTML = html;
  dom.tooltip.classList.remove('hidden');
  positionTooltip(x, y);
}

function hideTooltip() {
  state.tooltipTarget = null;
  if (dom.tooltip) dom.tooltip.classList.add('hidden');
}

function openGlossary() {
  const entries = state.glossaryEntries || [];
  openModal('词条图鉴', `<div class="glossary-grid">${entries.map((entry) => `<div class="glossary-card">
    <div><span class="g-name">${escapeHtml(entry.name)}</span><span class="g-key">${escapeHtml(entry.key)}</span></div>
    <div class="g-desc">${escapeHtml(entry.description)}</div>
  </div>`).join('')}</div>`);
}

function openScrolls() {
  if (!state.battle) return;
  const scrolls = state.battle.scrolls || [];
  if (!scrolls.length) {
    toast('当前没有装备秘卷');
    return;
  }
  openModal('选择秘卷', `<div class="deck-grid">${scrolls.map((scroll) => `<button type="button" class="choice-card" data-act="use-scroll" data-scroll-id="${escapeHtml(scroll.id)}" ${scroll.cooldown > 0 ? 'disabled' : ''}>
    <span class="c-label">${escapeHtml(card(scroll.id).name)}</span>
    <span class="c-desc">${scroll.cooldown > 0 ? `冷却 ${scroll.cooldown} 回合` : '可以立即使用'}</span>
  </button>`).join('')}</div>`);
}

async function handleAction(action, element) {
  switch (action) {
    case 'route':
      state.menuRoute = element.dataset.route;
      renderMenu();
      break;
    case 'new-run':
      await startNewRun();
      break;
    case 'load-save':
      await loadRunFromSlot(element.dataset.slot);
      break;
    case 'endless-save':
      await loadRunFromSlot(element.dataset.slot, true);
      break;
    case 'menu':
      await showMenu();
      break;
    case 'deck':
      openDeck();
      break;
    case 'help':
      openHelp();
      break;
    case 'close-modal':
      closeModal();
      break;
    case 'play':
      await playSelected();
      break;
    case 'end-turn':
      await endTurn();
      break;
    case 'scroll':
      openScrolls();
      break;
    case 'use-scroll':
      await useScroll(element.dataset.scrollId);
      break;
    case 'node':
      state.selectedNode = element.dataset.nodeId;
      renderMap();
      break;
    case 'enter-node':
      if (state.selectedNode) await chooseNode(state.selectedNode);
      break;
    case 'save':
      await saveRun();
      break;
    case 'reward':
      await claimReward(element.dataset.cardId);
      break;
    case 'skip-reward':
      await claimReward(null);
      break;
    case 'rest':
      state.restAction = element.dataset.rest;
      state.restTarget = null;
      if (state.restAction === 'CAMP') await restAction('CAMP');
      else renderRest();
      break;
    case 'rest-card':
      state.restTarget = element.dataset.uid;
      renderRest();
      break;
    case 'rest-confirm':
      await restAction(state.restAction, state.restTarget);
      break;
    case 'rest-cancel':
      state.restAction = null;
      state.restTarget = null;
      renderRest();
      break;
    case 'rest-choice':
      await restAction('TRAIN', null, element.dataset.choice);
      break;
    case 'shop-buy':
      await shopBuy(element.dataset.itemId);
      break;
    case 'leave-shop':
      await leaveShop();
      break;
    case 'event':
      await resolveEvent(element.dataset.optionId);
      break;
    case 'endless-after':
      await startEndless(state.run.run_id);
      break;
    case 'save-after':
      if (state.run?.game_over && state.run?.victory) {
        // Victory saves are automatic, but this gives an explicit local action.
        await saveRun();
      }
      break;
    default:
      break;
  }
}

async function loadRunFromSlot(slot, endless = false) {
  const loaded = await api('/saves/load', { method: 'POST', body: { slot } });
  if (endless) {
    const next = await api(`/runs/${encodeURIComponent(loaded.run_id)}/endless`, { method: 'POST', body: {} });
    await loadRun(next.run_id);
  } else {
    await loadRun(loaded.run_id);
  }
}

async function boot() {
  dom.bootView.classList.remove('hidden');
  dom.bootStatus.textContent = '正在检测本地 FastAPI 与 C++ 引擎...';
  try {
    const [health, cards, tokens, relics, events, glossary, uiKeys] = await Promise.all([
      api('/health'),
      api('/catalog/cards'),
      api('/catalog/tokens'),
      api('/catalog/relics'),
      api('/catalog/events'),
      api('/glossary'),
      api('/ui-keys'),
    ]);
    state.health = health;
    state.cards = new Map([...cards, ...tokens].map((item) => [item.id, item]));
    state.relics = new Map(relics.map((item) => [item.id, item]));
    state.events = new Map(events.map((item) => [item.id, item]));
    state.glossaryEntries = glossary.entries || [];
    state.glossary = new Map(state.glossaryEntries.map((entry) => [entry.key, entry]));
    state.glossaryAliases = new Map();
    for (const entry of state.glossaryEntries) {
      for (const alias of entry.aliases || []) state.glossaryAliases.set(alias, entry.key);
    }
    state.uiLabels = uiKeys.labels || {};
    state.uiAttributes = uiKeys.attributes || {};
    state.uiAliases = uiKeys.aliases || {};
    for (const [alias, key] of Object.entries(state.uiAliases)) state.glossaryAliases.set(alias, key);
    state.saves = await api('/saves');
    await restoreOrMenu();
    dom.bootView.classList.add('hidden');
    state.booted = true;
  } catch (error) {
    dom.bootStatus.textContent = `启动失败：${error.message || error}`;
    dom.bootStatus.style.color = 'var(--red)';
    toast('无法连接本地战斗引擎，请确认 server.js 的后台进程已启动。', true);
  }
}

function bindEvents() {
  document.addEventListener('click', async (event) => {
    if (event.target === dom.modalRoot) {
      closeModal();
      return;
    }
    const actionElement = event.target.closest('[data-act]');
    if (!actionElement) return;
    const action = actionElement.dataset.act;
    await runAction(() => handleAction(action, actionElement));
  });

  document.addEventListener('click', async (event) => {
    const cardElement = event.target.closest('[data-card-index]');
    if (cardElement) {
      const now = Date.now();
      const key = cardElement.dataset.cardIndex;
      if (state.lastCardClickKey === key && now - (state.lastCardClick || 0) < 420) return;
      state.lastCardClickKey = key;
      state.lastCardClick = now;
      selectCard(Number(cardElement.dataset.cardIndex));
      await runAction(playSelected);
      return;
    }
    const nodeElement = event.target.closest('[data-node-id]');
    if (nodeElement) {
      const now = Date.now();
      const key = nodeElement.dataset.nodeId;
      if (state.lastNodeClickKey === key && now - (state.lastNodeClick || 0) < 420) return;
      state.lastNodeClickKey = key;
      state.lastNodeClick = now;
      state.selectedNode = nodeElement.dataset.nodeId;
      await runAction(() => chooseNode(nodeElement.dataset.nodeId));
    }
  });

  document.addEventListener('mouseover', (event) => {
    const tipTarget = event.target.closest('[data-card-tip], [data-relic-tip], [data-tip], [data-glossary]');
    if (tipTarget) showTooltip(tipTarget, event.clientX, event.clientY);
    const cardElement = event.target.closest('[data-card-index]');
    if (cardElement && state.battle) previewCard(Number(cardElement.dataset.cardIndex));
    const nodeElement = event.target.closest('[data-node-id]');
    if (nodeElement && state.run) {
      const node = state.run.current_nodes.find((item) => item.id === nodeElement.dataset.nodeId);
      const detail = $('nodeDetail');
      if (detail && node) detail.innerHTML = nodeDetailHtml(node);
    }
  });

  document.addEventListener('mousemove', (event) => {
    if (state.tooltipTarget) positionTooltip(event.clientX, event.clientY);
  });

  document.addEventListener('mouseout', (event) => {
    const tipTarget = event.target.closest('[data-card-tip], [data-relic-tip], [data-tip], [data-glossary]');
    if (tipTarget && !tipTarget.contains(event.relatedTarget)) hideTooltip();
    if (event.target.closest('[data-card-index]')) restoreSelectedDetail();
  });

  document.addEventListener('focusin', (event) => {
    const tipTarget = event.target.closest('[data-card-tip], [data-relic-tip], [data-tip], [data-glossary]');
    if (tipTarget) {
      const rect = tipTarget.getBoundingClientRect();
      showTooltip(tipTarget, rect.left, rect.bottom);
    }
  });
  document.addEventListener('focusout', hideTooltip);
  window.addEventListener('scroll', hideTooltip, true);

  document.addEventListener('keydown', async (event) => {
    if (event.target.matches('input, select, textarea')) return;
    if (event.key === 'Escape') {
      if (state.modal) { event.preventDefault(); closeModal(); }
      return;
    }
    if (event.key.toLowerCase() === 'd') {
      if (state.run) { event.preventDefault(); openDeck(); }
      return;
    }
    if (event.key.toLowerCase() === 'g') {
      event.preventDefault();
      openGlossary();
      return;
    }
    if (event.key === '?') {
      event.preventDefault();
      openHelp();
      return;
    }
    if (state.modal) return;
    if (state.battle) {
      if (/^[1-9]$/.test(event.key)) {
        event.preventDefault();
        selectCard(Number(event.key) - 1);
        return;
      }
      if (event.key === 'Enter') {
        event.preventDefault();
        await runAction(playSelected);
        return;
      }
      if (event.key.toLowerCase() === 'e') {
        event.preventDefault();
        await runAction(endTurn);
        return;
      }
      if (event.key.toLowerCase() === 's') {
        event.preventDefault();
        openScrolls();
        return;
      }
    } else if (state.run && !state.run.pending && state.run.current_nodes) {
      if (event.key.toLowerCase() === 'd') return;
      if (/^[1-9]$/.test(event.key)) {
        const node = state.run.current_nodes[Number(event.key) - 1];
        if (node) {
          state.selectedNode = node.id;
          renderMap();
        }
        return;
      }
      if (event.key === 'Enter' && state.selectedNode) {
        event.preventDefault();
        await runAction(() => chooseNode(state.selectedNode));
      }
    }
  });

  dom.glossaryButton.addEventListener('click', () => openGlossary());
  dom.deckButton.addEventListener('click', () => openDeck());
  dom.helpButton.addEventListener('click', () => openHelp());
  dom.menuButton.addEventListener('click', () => runAction(showMenu));
}

document.addEventListener('DOMContentLoaded', () => {
  dom.runStats = $('runStats');
  dom.glossaryButton = $('glossaryButton');
  dom.deckButton = $('deckButton');
  dom.helpButton = $('helpButton');
  dom.menuButton = $('menuButton');
  dom.bootView = $('bootView');
  dom.bootStatus = $('bootStatus');
  dom.menuView = $('menuView');
  dom.gameView = $('gameView');
  dom.gameLayout = $('gameLayout');
  dom.modalRoot = $('modalRoot');
  dom.tooltip = $('tooltip');
  dom.toast = $('toast');
  bindEvents();
  boot();
});
