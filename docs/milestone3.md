# Milestone 3 — Node.js Terminal Client

## Launch

```powershell
cd Game/NARUTO
npm install --prefix node_cli
node node_cli/index.js
# or
.\play.bat
```

The client is CommonJS with `chalk` and `neo-blessed` (full-screen TUI).
It writes ANSI colors only to a TTY, clears between screens rather than polling,
and uses UTF-8 Chinese text throughout; this avoids the flicker/encoding problems
common in PowerShell under heavy refresh.

## Automatic backend lifecycle

`node_cli/backend.js`:

1. Probes `http://127.0.0.1:8000/health`.
2. If healthy, connects without owning the server.
3. Otherwise:
   - finds `build/naruto_cli.exe`;
   - if missing, runs `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DNARUTO_BUILD_PYTHON=OFF`
     and `cmake --build build --target naruto_cli`;
   - spawns `python python/campaign_manager.py` with inherited environment;
   - waits for `/health`.
4. On exit/SIGINT it runs `taskkill /PID <pid> /T /F` on Windows (or SIGTERM),
   but only if it actually started the server.

## Screens

- Main menu: new game / loaded saves / endless tower / quit.
- New game: Uzumaki, Uchiha, Chaos (if unlocked), then Lv.0–5.
- Map: act/layer, HP, ryo, relics, scrolls, deck size, node list.
- Battle:
  - enemy HP/block/dodge, intent, stage, ice mirrors, Danzo eyes, Kaguya space,
    Shinra reflection, Kamui intangibility;
  - player HP/chakra/block/clones/nature/bijuu/blindness, summons, scroll CD,
    statuses;
  - numbered hand and card costs/types.
- Rewards: 3-card choice or skip.
- Rest: camp/refine/purify/training (with card selection).
- Shop: stock, prices, buy, leave.
- Event: option descriptions and risk/reward.
- Save/load: map-boundary snapshots via `/saves`, `/runs/{id}/save`,
  `/saves/load`. A save is refused during an active battle.
- Endless: load a completed save and enter the tower; scale is 15% per floor.

## Files

| File | Purpose |
| :--- | :--- |
| `node_cli/index.js` | Menu, campaign loop, battle loop and all sub-screens. |
| `node_cli/backend.js` | Health probe, auto build, subprocess lifecycle. |
| `node_cli/api.js` | Fetch wrapper for all FastAPI routes. |
| `node_cli/tui.js` | neo-blessed full-screen layout, mouse/keyboard routing, modals. |
| `node_cli/smoke_test.js` | Automated end-to-end test. |
| `play.bat` | Windows one-click launcher (npm install if needed). |

## TUI layout

- Header (3 rows): title, act/layer, turn/gold/difficulty, clickable
  `[帮助(?)]`, `[卡组(D)]`, `[退出(Q)]`.
- Battle: 26% player / 48% hand-detail-log / 26% enemy. The center is split into
  hand, selected-card detail + action buttons, and scrollable colored log.
- Map/non-combat: 30% player / 70% map and current node list.
- Action buttons: `[打出选中]`, `[使用秘卷]`, `[结束回合]`.
- Mouse: single click selects, double click executes; wheel scrolls logs/lists.
- Keyboard: arrows/W/S, Enter, 1-9, Tab, E, S, D, ?/H, Q.
- All labels are plain text/ASCII markers; no Emoji width dependence.

## Smoke test

```powershell
cd node_cli
npm test
npm run test:tui
```

`npm test` starts the backend, creates a run, enters the first combat node,
plays an affordable card, ends the turn, saves and loads a separate
map-boundary run, then verifies that the backend process it owned has been
stopped. `npm run test:tui` renders the battle layout and help/deck modals with
in-memory blessed streams, without needing a real TTY.

CTest runs the backend smoke through `naruto_node_cli_smoke` and the headless UI layout through `naruto_tui_render`.
