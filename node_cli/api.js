'use strict';

const { BASE_URL } = require('./backend');

class ApiError extends Error {
  constructor(message, status) {
    super(message);
    this.name = 'ApiError';
    this.status = status;
  }
}

class ApiClient {
  constructor(baseUrl = BASE_URL) {
    this.baseUrl = baseUrl;
    this.cards = new Map();
    this.relics = new Map();
    this.events = new Map();
  }

  async request(path, options = {}) {
    const { method = 'GET', body, timeoutMs = 10000 } = options;
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), timeoutMs);
    try {
      const response = await fetch(`${this.baseUrl}${path}`, {
        method,
        headers: body === undefined ? undefined : { 'Content-Type': 'application/json' },
        body: body === undefined ? undefined : JSON.stringify(body),
        signal: controller.signal,
      });
      let payload = null;
      const text = await response.text();
      if (text) {
        try {
          payload = JSON.parse(text);
        } catch {
          payload = { detail: text };
        }
      }
      if (!response.ok) {
        const detail = payload && payload.detail ? payload.detail : `${response.status} ${response.statusText}`;
        throw new ApiError(typeof detail === 'string' ? detail : JSON.stringify(detail), response.status);
      }
      return payload;
    } catch (error) {
      if (error.name === 'AbortError') throw new ApiError('请求后端超时', 0);
      throw error;
    } finally {
      clearTimeout(timer);
    }
  }

  async loadCatalogs() {
    const [cards, tokens, relics, events] = await Promise.all([
      this.request('/catalog/cards'),
      this.request('/catalog/tokens'),
      this.request('/catalog/relics'),
      this.request('/catalog/events'),
    ]);
    this.cards = new Map([...cards, ...tokens].map((card) => [card.id, card]));
    this.relics = new Map(relics.map((relic) => [relic.id, relic]));
    this.events = new Map(events.map((event) => [event.id, event]));
    return { cards, relics, events };
  }

  health() {
    return this.request('/health');
  }

  createRun(payload) {
    return this.request('/runs', { method: 'POST', body: payload });
  }

  getRun(runId) {
    return this.request(`/runs/${encodeURIComponent(runId)}`);
  }

  getBattle(runId) {
    return this.request(`/runs/${encodeURIComponent(runId)}/battle`);
  }

  chooseNode(runId, nodeId) {
    return this.request(`/runs/${encodeURIComponent(runId)}/node`, {
      method: 'POST',
      body: { node_id: nodeId },
    });
  }

  play(runId, cardId, target = 'ENEMY', handIndex = null, instanceId = null) {
    const body = { card_id: cardId, target };
    if (handIndex !== null && handIndex !== undefined) body.hand_index = handIndex;
    if (instanceId) body.instance_id = instanceId;
    return this.request(`/runs/${encodeURIComponent(runId)}/battle/play`, {
      method: 'POST',
      body,
    });
  }

  endTurn(runId) {
    return this.request(`/runs/${encodeURIComponent(runId)}/battle/end-turn`, {
      method: 'POST',
      body: {},
    });
  }

  useScroll(runId, cardId) {
    return this.request(`/runs/${encodeURIComponent(runId)}/battle/scroll`, {
      method: 'POST',
      body: { card_id: cardId },
    });
  }

  claimReward(runId, cardId) {
    return this.request(`/runs/${encodeURIComponent(runId)}/reward`, {
      method: 'POST',
      body: { card_id: cardId },
    });
  }

  rest(runId, action, targetUid = null, choice = null) {
    return this.request(`/runs/${encodeURIComponent(runId)}/rest`, {
      method: 'POST',
      body: { action, target_uid: targetUid, choice },
    });
  }

  buy(runId, itemId) {
    return this.request(`/runs/${encodeURIComponent(runId)}/shop/buy`, {
      method: 'POST',
      body: { item_id: itemId },
    });
  }

  leaveShop(runId) {
    return this.request(`/runs/${encodeURIComponent(runId)}/shop/leave`, {
      method: 'POST',
      body: {},
    });
  }

  resolveEvent(runId, optionId) {
    return this.request(`/runs/${encodeURIComponent(runId)}/event`, {
      method: 'POST',
      body: { option_id: optionId },
    });
  }

  listSaves() {
    return this.request('/saves');
  }

  saveGame(runId, slot = null) {
    return this.request(`/runs/${encodeURIComponent(runId)}/save`, {
      method: 'POST',
      body: { slot },
    });
  }

  loadGame(slot) {
    return this.request('/saves/load', {
      method: 'POST',
      body: { slot },
    });
  }

  startEndless(runId) {
    return this.request(`/runs/${encodeURIComponent(runId)}/endless`, {
      method: 'POST',
      body: {},
    });
  }

  card(id) {
    return this.cards.get(id) || { id, name: id, cost: 0, type: 'NINJUTSU', tags: [] };
  }

  relic(id) {
    return this.relics.get(id) || { id, name: id, rarity: 'COMMON', effects: {} };
  }

  event(id) {
    return this.events.get(id) || { id, name: id, text: '', options: [] };
  }
}

module.exports = { ApiClient, ApiError };
