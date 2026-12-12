# Local Web Front End

## Run

```powershell
cd Game/NARUTO
npm install --prefix node_cli
node node_cli/server.js
# or
.\play.bat
```

`server.js` performs four jobs:

1. Reuses an existing FastAPI backend on `127.0.0.1:8000`, or starts
   `python python/campaign_manager.py` after ensuring `naruto_cli.exe` exists
   (CMake + Ninja auto-build if necessary).
2. Serves `node_cli/public/` on `127.0.0.1:3000`.
3. Proxies every `/api/*` request to `127.0.0.1:8000`; the browser never makes
   a cross-origin request.
4. Opens the system browser and tears down only the Python process it owns on
   `SIGINT` / `SIGTERM` / uncaught error / normal terminal close.

The HTTP server is plain Node.js `http`, with no React/Webpack/bundler. The
front end is three files: `index.html`, `styles.css`, `app.js`.

## UI structure

- Header: title, act, turn/layer, gold, difficulty, deck/help/main-menu buttons.
- Battle: 26% player / 48% hand + detail + actions + log / 26% enemy.
  - Right intent panel has a red warning border.
  - Boss mechanics: ice mirrors, Danzo eyes, Kaguya space, Shinra reflection,
    Obito intangibility.
- Map/non-combat: 30% fixed player panel / 70% dynamic panel.
  - The dynamic panel switches in place between the 12-layer route, rewards,
    camp, shop and event without leaving the page.
- Mouse: hover previews cards/nodes; single click selects; double click plays
  or enters; all action buttons are clickable.
- Keyboard: `1-9` select hand cards, `Enter` play/confirm, `E` end turn, `S`
  scrolls, `D` deck, `?` help, `Escape` close modal.
- Logs are color-coded and scrollable.

## Information transparency / tooltips

- `data/glossary.json` keeps the authoritative 36 core entries plus every status/attribute key emitted by cards, enemies and C++ (`data/ui_keys.json` mirrors the frontend labels).
- FastAPI exposes it at `/glossary` and the direct alias `/api/glossary`; the
  browser requests `/api/glossary` through the same Node proxy.
- `data/cards.json` carries `description` and derived `keywords` for all 232
  cards. `tools/card_descriptions.py` is the source of truth used by
  `tools/build_cards.py`.
- Every card/state/merchant/reward/deck/summon/scroll/relic badge has a
  viewport-clamped hover tooltip; the header `[词条图鉴]` button (`G`) opens the
  full glossary.
- The player panel distinguishes `影分身[实体]` (`clones`) from
  `幻影闪避[基础分身]` (`PHANTOM_EVASION`), and B14 is verified to create no
  shadow-clone entity.
- Enemy state includes `passive_name`, `passive_desc`, concrete `intent_desc`,
  and `last_enemy_action`.
- Izanami (`UC58`) and the delayed meteor (`UC79`) are implemented as actual
  engine statuses/turns, not text-only approximations.
- Uchiha eye loss is cross-battle: `RunState.lost_eyes` (0..2), persisted in
  saves and carried into endless. `UC57` / `UC58` are exhausted and consume one
  eye. One eye gives -15% base accuracy and halves Sharingan dodge, sealing
  `UC54` / `UC61`; two eyes seal ordinary doujutsu but allow Susanoo, fire,
  lightning, taijutsu and Rinnegan. `UC59` / `UC73` clear the condition; the
  shop offers a 120-ryo spare Sharingan.
- `data/ui_keys.json` is loaded through `/ui-keys` and supplies Chinese labels
  plus signed attribute formatting (`SPEED` positive/negative, etc.).
  `naruto_campaign_unit` includes a coverage test that scans cards, enemies and
  C++ status constants and fails on any missing glossary/UI label.

## Refresh restore

The page calls `GET /api/runs` on load. FastAPI returns in-memory run summaries
in reverse creation order. The latest non-ended run is loaded; if it is in a
battle, `/api/runs/{id}/battle` restores the battle view. The same lookup is what
the smoke test validates after ending a turn.

## Smoke tests

```powershell
cd node_cli
npm test           # C++/FastAPI combat bridge, save/load
npm run test:web   # server.js static page + proxy + full opening flow + refresh list
npm run test:tui   # optional legacy TUI layout renderer
```

`web_smoke_test.js` starts `server.js` on `3105` with `NARUTO_NO_OPEN=1`, fetches
the HTML and `/api/health`, creates a run, enters the first combat, plays an
affordable card, ends the turn, checks `GET /api/runs` (refresh restore) and
kills the owned backend tree.

CTest includes `naruto_web_smoke` alongside the CLI/campaign/TUI tests.
