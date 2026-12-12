# Milestone 2 — Enemy AI, Campaign, and the Python Subprocess Bridge

Milestone 2 adds the run layer without changing the 232-card core contract.

## 1. ABI-safe Python integration

The supported path is:

```text
Node.js CLI / FastAPI / tests
        │  HTTP or Python calls
        ▼
python/campaign_manager.py + python/engine_bridge.py
        │  one UTF-8 JSON object per stdin/stdout line
        ▼
build/naruto_cli.exe  (C++17, no CPython linkage)
```

`EngineBridge` starts `naruto_cli` once and keeps it alive. Python never links
the MinGW C++ runtime into an MSVC-built CPython, so pybind11 ABI mismatches are
avoided. The optional `naruto_engine` pybind11 target remains available with
`-DNARUTO_BUILD_PYTHON=ON`, but it is off by default.

### CLI protocol

Requests:

```json
{"cmd":"ping"}
{"cmd":"start","enemy_id":"M1_01","deck":["B01","B02"],"opening_hand":5}
{"cmd":"play","card_id":"B01","target":"ENEMY"}
{"cmd":"end_turn"}
{"cmd":"state"}
{"cmd":"add_status","target":"ENEMY","key":"HIRAISHIN_MARK","stacks":2}
{"cmd":"modifier","summon_duration_bonus":1}
{"cmd":"use_scroll","card_id":"SC03"}
```

Responses are always a single JSON object with `ok`; most mutation commands
include a `state` snapshot. `state` exposes HP, block, chakra, statuses, hand,
enemy AI intent, boss stage, ice mirrors, izanagi count, space and recent log.

## 2. EnemyAI

`EnemyAI` (`include/naruto/EnemyAI.hpp`) is data-driven from `data/enemies.json`.

- `SEQ`: loop through `ai.sequence`.
- `WEIGHT`: random weighted skill table; ultimate skills cannot repeat more
  than twice in a row.
- `PHASE`: when HP crosses `threshold` percent, switch mode/sequence/weights.
- `stages`: multi-HP-pool bosses switch stages seamlessly; player state is not
  reset. Pain uses `160 → 120 → 200`.
- `onLethal` hooks: Danzo's five-eye Izanagi, undead first-fatal survival, and
  stage transitions.
- `modifyIncomingDamage`: White's ice mirrors, Obito's even-turn Kamui,
  Pain's ninjutsu reduction, Itachi's damage reduction, Kaguya's immunities.

Implemented boss mechanics:

| Boss | Hook |
| :--- | :--- |
| 白 | 3 mirrors × 12 shield, 15% dodge each; broken mirrors remove dodge; refresh every 3 turns. |
| 佩恩六道 | 3 stages; Shinra Tensei skill sets a reflection window that returns ninjutsu/tool damage to the player. |
| 团藏 | `izanagi_count=5`, revive at 55 HP, clear debuffs. |
| 带土 | Even game turns: normal damage blocked; Hiraishin/space-time/true damage bypass. |
| 辉夜 | Rotates LAVA / ICE / GRAVITY every 3 turns. Lava deals end-turn damage, ice adds card cost, gravity halves taijutsu/tool damage. |

Data shape:

```json
{
  "id": "BOSS3_UZ",
  "kind": "BOSS",
  "act": "3",
  "hp": 400,
  "ai": {"mode": "SEQ", "sequence": ["S1", "S2"]},
  "skills": {
    "S1": {"name": "修罗道轰炸", "effects": [{"action": "DEAL_DAMAGE", "value": 20, "target": "PLAYER"}]}
  },
  "stages": [
    {"name": "修罗 + 饿鬼", "hp": 160, "sequence": ["S1", "S2"]}
  ]
}
```

## 3. Campaign manager

`python/campaign_manager.py` is standard-library-only for its core. It provides:

- 12-layer branching maps with `COMBAT / ELITE / REST / SHOP / EVENT / BOSS`;
  every act ends with a BOSS at layer 12.
- Four acts; boss victory heals to full and raises the per-turn chakra ceiling
  from 3 to 4/5/6.
- Post-combat gold and 3-card rewards; elite/boss relics.
- Rest choices: camp (35%, 20% at Lv.4), refine, purify, one-per-act training.
- Shop stock, rarity/tier filtering, relic and scroll purchases, card removal.
- 12 events with risk/reward option effects.
- 20 relics; their static and in-battle hooks are translated into engine
  statuses or CLI modifiers.
- Difficulty Lv.0–5:
  - Lv.1 shop +20%.
  - Lv.2 starts with `TOKEN_WANTED`.
  - Lv.3 bosses start with 15 block + control immunity.
  - Lv.4 camp healing 20%, normal combats do not drop tier 3+ cards.
  - Lv.5 adds the true final battle after Kaguya.
- Chaos mode unlocks after one victory and uses the union of Uzumaki/Uchiha
  pools.
- Profile persistence in `data/campaign_profile.json` for chaos unlock count.
- Endless mode carries a completed deck/relic set into a new tower; the CLI
  scales enemy HP and damage by `1.15^(floor-1)`.

FastAPI surface (optional dependency):

```text
GET  /health
GET  /catalog/cards
GET  /catalog/relics
GET  /catalog/events
POST /runs
GET  /runs/{run_id}
GET  /runs/{run_id}/battle
POST /runs/{run_id}/node
POST /runs/{run_id}/battle/play
POST /runs/{run_id}/battle/end-turn
POST /runs/{run_id}/battle/scroll
POST /runs/{run_id}/reward
POST /runs/{run_id}/rest
POST /runs/{run_id}/shop/buy
POST /runs/{run_id}/shop/leave
POST /runs/{run_id}/event
POST /runs/{run_id}/endless
GET  /saves
POST /runs/{run_id}/save
POST /saves/load
```

Run it with:

```powershell
python -m pip install -r python/requirements.txt
python python/campaign_manager.py
# http://127.0.0.1:8000/docs
```

## 4. Data files

| File | Contents |
| :--- | :--- |
| `data/cards.json` | 232 original cards. |
| `data/tokens.json` | Curse/status token cards used by difficulty and events. |
| `data/enemies.json` | 16 minions, 12 elites, 9 boss variants (37 entries). |
| `data/relics.json` | 20 relics. |
| `data/events.json` | 12 events with two options each. |

## 5. Tests

`ctest --test-dir build --output-on-failure` runs:

1. `naruto_battle_smoke` — 65 checks over all 232 cards and the five core hooks.
2. `naruto_enemy_ai` — 33 checks for SEQ/WEIGHT/PHASE and boss hooks.
3. `naruto_cli_smoke` — Python subprocess JSON-lines integration.
4. `naruto_campaign_unit` — map/rest/shop/event/relic/difficulty/chaos logic.
5. `naruto_campaign_engine` — campaign → C++ CLI end-to-end battle.

## 6. Scope

The campaign layer intentionally keeps presentation and HTTP transport thin.
It does not include a Node.js UI yet; the FastAPI contract is the integration
point for that next layer. Very complex card text is represented by the closest
engine primitives rather than one-off card-ID branches.
