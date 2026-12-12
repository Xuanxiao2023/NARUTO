# NARUTO — Roguelike Card Battle Engine

C++17 战斗内核 + 数据驱动卡牌/敌人 + Python 战役层 + JSON-lines 子进程桥接。

当前覆盖 **Milestone 1 + 2 + 3 + Web 前端**：

- 232 张卡牌、全部 `EffectAction` 可执行。
- 五大核心战斗钩子：影分身、飞雷神、失明度、伊邪那岐、通灵/秘卷。
- `EnemyAI`：`SEQ` / `WEIGHT` / `PHASE`，多阶段 Boss，关键 Boss 机制。
- 12 层分支肉鸽地图、四章节、休息/商店/事件/秘宝、难度 Lv.0~5、Chaos 混血模式。
- C++ `naruto_cli` 通过 stdin/stdout 单行 JSON 与 Python 通信，避免 MinGW C++ 与 MSVC Python 的 pybind11 ABI 混编。
- `CampaignManager` + 可选 FastAPI，以及 `node_cli/` 本地 Web 客户端（保留可选 TUI）。

详细设计见 [docs/milestone2.md](docs/milestone2.md)、[docs/milestone3.md](docs/milestone3.md)、[docs/milestone4.md](docs/milestone4.md)、[docs/card_audit.md](docs/card_audit.md)、[docs/card_instances.md](docs/card_instances.md) 与 [docs/glossary_rewrite.md](docs/glossary_rewrite.md) 与 [docs/event_relic_audit.md](docs/event_relic_audit.md)。

## 目录结构

```text
NARUTO/
├─ CMakeLists.txt
├─ include/naruto/
│  ├─ BattleEngine.hpp      # 回合状态机、伤害管线、五类核心钩子
│  ├─ Enemy.hpp             # 敌人/技能/阶段/机制数据
│  ├─ EnemyAI.hpp           # SEQ/WEIGHT/PHASE + Boss 钩子
│  ├─ Card.hpp / EffectSystem.hpp / BuffSystem.hpp / SummonSystem.hpp
│  └─ Entity.hpp / Types.hpp / Json.hpp
├─ src/                     # 对应实现 + naruto_cli.cpp
├─ data/
│  ├─ cards.json            # 232 张卡
│  ├─ tokens.json           # 难度/事件诅咒 token
│  ├─ enemies.json          # 16 小兵 + 12 精英 + 9 Boss 变体
│  ├─ relics.json           # 20 秘宝
│  ├─ events.json           # 12 奇遇
│  ├─ glossary.json         # 36 条核心词条 + 全部状态/属性补充
│  ├─ ui_keys.json          # 前端中文状态标签与属性正负格式
│  └─ cards.schema.json
├─ node_cli/                # 本地 Web 客户端 + 可选 TUI
│  ├─ server.js             # :3000 静态页 + /api 代理 + 自动拉起 :8000
│  ├─ public/               # 原生 HTML/CSS/JS 单页（暗黑霓虹风）
│  ├─ index.js / tui.js     # 旧版偏终端 TUI，可用 npm run tui 启动
│  ├─ backend.js            # 端口检测、自动构建/启动/清理 FastAPI
│  ├─ api.js
│  ├─ smoke_test.js         # npm test 后端链路冒烟
│  ├─ web_smoke_test.js     # 静态页 + /api 代理 + 战斗链路冒烟
│  └─ tui_render_test.js    # 无 TTY TUI 布局测试
├─ play.bat                 # Windows 一键启动
├─ python/
│  ├─ engine_bridge.py      # 常驻 subprocess + 单行 JSON
│  ├─ campaign_manager.py   # 肉鸽战役 + 可选 FastAPI + 存档
│  ├─ bindings.cpp          # 可选 pybind11（默认关闭）
│  ├─ test_engine_bridge.py
│  ├─ test_campaign.py
│  └─ test_campaign_integration.py
├─ tests/                   # C++ 测试
├─ tools/                   # cards/enemies 数据生成器
│  ├─ build_cards.py        # 232 卡牌生成 + description/keywords
│  └─ card_descriptions.py  # 标准中文简介与词条 key 推导
└─ docs/                    # 效果原语、M2/M3/M4 设计
```

## 构建（已验证）

本机使用 UCRT64 g++ 16.2 / CMake / Ninja：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

默认不构建 pybind11（避免 ABI 混编）。若确实需要 CPython 扩展：

```powershell
python -m pip install pybind11
cmake -S . -B build -G Ninja `
  "-Dpybind11_DIR=$(python -m pybind11 --cmakedir)" `
  -DNARUTO_BUILD_PYTHON=ON
```

直接 g++ 构建测试：

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude `
  src/Types.cpp src/Json.cpp src/Card.cpp src/BuffSystem.cpp `
  src/Entity.cpp src/SummonSystem.cpp src/EffectSystem.cpp `
  src/Enemy.cpp src/EnemyAI.cpp src/BattleEngine.cpp `
  tests/test_battle.cpp -o test_battle.exe
.\test_battle.exe --cards data\cards.json
```

## 子进程 JSON 桥

`naruto_cli` 启动时加载卡牌/敌人/可选 token，之后每行一个请求：

```json
{"cmd":"start","enemy_id":"BOSS1_UZ","deck":["B01","B02","B03"],"opening_hand":5}
{"cmd":"play","card_id":"B01","target":"ENEMY"}
{"cmd":"end_turn"}
{"cmd":"state"}
```

响应始终是一个 JSON 对象；`start/play/end_turn/state` 返回完整 `state`，包含：

- 玩家/敌人 HP、护甲、查克拉、状态、分身、资源槽；
- 手牌（含费用、类型、标签、临时牌）；
- 敌人 `enemy_ai`：当前阶段、意图、冰镜、伊邪那岐计数、空间、反射/虚化；
- 最近 40 条战斗日志。

Python：

```python
from engine_bridge import EngineBridge

with EngineBridge() as engine:
    engine.start_battle(enemy_id="M1_01", opening_hand=0, draw_per_turn=0,
                        deck=["B01", "B02", "B03"])
    engine.add_card("B01")
    print(engine.play("B01"))
    print(engine.state())
```

环境变量 `NARUTO_CLI`、`NARUTO_CARDS`、`NARUTO_ENEMIES`、`NARUTO_TOKENS`
可覆盖默认路径。

## 战役层

```python
from campaign_manager import CampaignManager

manager = CampaignManager()
run = manager.start_run(route="UZUMAKI", difficulty=2, seed=42)
node = run.layers[0][0]
manager.choose_node(run.run_id, node.node_id)
print(manager.battle_state(run.run_id))
```

包含：

- **地图**：12 层，每层 2~3 条岔路，第 12 层固定 Boss；四章推进，Boss 后回满血且每回合查克拉上限 +1（3→4→5→6）。
- **节点**：`COMBAT / ELITE / REST / SHOP / EVENT / BOSS`。
- **奖励**：金币、3 选 1 卡牌；精英/Boss 掉秘宝；商店与移除服务。
- **休息**：露营、精炼、提纯、每章一次特训。
- **难度**：Lv.1 商店涨价，Lv.2 通缉令，Lv.3 Boss 霸体/护甲，Lv.4 营地削弱/掉落限制，Lv.5 辉夜后真终结谷连战。
- **Chaos**：任意路线通关后解锁，卡池/商店混合漩涡与宇智波。
- **无尽轮回塔**：通关后可带成型卡组进入；每层敌人 HP/攻击按 `15%` 递增，CLI 会按倍率缩放敌人数据。
- **FastAPI**：`python -m pip install -r python/requirements.txt` 后 `python python/campaign_manager.py`，打开 `http://127.0.0.1:8000/docs`。

### 本地 Web 客户端（主入口）

```powershell
cd Game/NARUTO
npm install --prefix node_cli
node node_cli/server.js
# 或
.\play.bat
```

启动行为：

1. 检测 `127.0.0.1:8000`；已有 FastAPI 后端则直接复用。
2. 若没有后端，检查 `build/naruto_cli.exe`；缺失时用 CMake + Ninja 自动构建，并后台启动 `python python/campaign_manager.py`。
3. 在 `127.0.0.1:3000` 启动静态页面服务，自动打开系统默认浏览器。
4. `/api/*` 由 Node.js HTTP 服务原样代理到 `127.0.0.1:8000`，浏览器不产生 CORS。
5. 关闭终端 / Ctrl+C 时先关闭页面服务，再只清理由本进程启动的 Python 后端。
6. 页面刷新时查询 `/api/runs`，自动恢复最近进行中的战役/战斗。

界面为暗黑霓虹风：战斗三栏（26% / 48% / 26%），地图与非战斗两栏（30% / 70%）；支持卡牌/节点悬停预览、单击卡牌或节点触发、按钮/Enter 执行、数字键 1-9 选牌、E/S/D 快捷键、战斗日志与卡组/帮助/秘卷/词条图鉴弹窗。

所有卡牌、商店/战后奖励、卡组、玩家与敌方状态徽章、意图、通灵兽、秘卷、遗物均有全域 Tooltip，并按视口边缘自动翻转/钳制。`影分身[实体]`与`幻影闪避[基础分身]`在左栏拆成独立两格；卡牌 Tooltip 同时显示标准简介、关联词条与当前引擎实际结算数值。顶栏 `[词条图鉴]`（`G`）展示 `data/glossary.json` 的全部状态/属性词条（含 36 条核心词条）。

宇智波眼睛机制为跨战斗永久状态：`lost_eyes` 0~2；`UC57`/`UC58` 消耗一只眼且本场消耗，独眼降命中并封印 `UC54`/`UC61`，双目失明封印普通瞳术但保留须佐/火遁/雷遁/体术/轮回眼；`UC59`、`UC73` 可复明，商店另有 120 两备用写轮眼。

端到端冒烟：

```powershell
cd node_cli
npm test          # C++ CLI / FastAPI 战斗链路
npm run test:web  # server.js 静态页 + /api 代理 + 开局/选节点/出牌/结束回合/刷新恢复
npm run test:tui  # 可选旧版 TUI 布局测试
```

## 敌人 AI 与 Boss 钩子

`EnemyAI` 完全由 `data/enemies.json` 驱动；战斗状态额外透传 `passive_name`、`passive_desc`、完整的 `intent_desc`（伤害/段数/护甲/状态）与 `last_enemy_action`（刚执行动作详情）：

- `SEQ` 严格循环；`WEIGHT` 权重随机且终极大招连续不超过 2 次；`PHASE` 血量阈值切换技能组。
- 多阶段 Boss（佩恩、角都）通过 `stages` 无缝切换，玩家状态不重置。
- 已实现机制：
  - **白**：3 面冰镜，每面 12 盾/15% 闪避；破镜移除闪避；每 3 回合刷新；本体在镜存在时受伤减半。
  - **佩恩六道**：3 阶段；神罗天征窗口反射忍术/忍具伤害。
  - **团藏**：5 层伊邪那岐，致死回 55 HP 并清负面。
  - **带土**：偶数回合虚化，普通伤害免疫；飞雷神/时空/真实伤害可穿透。
  - **辉夜**：每 3 回合熔岩/冰雪/超重力空间切换，分别影响双方伤害、费用、闪避与体术/忍具伤害。
  - 此外有君麻吕物理减伤、鼬减伤/病重自损、秽土首次锁血等。

## 测试

`ctest --test-dir build --output-on-failure` 当前 8/8 通过：

1. `naruto_battle_smoke` — 232 卡加载、全部非秘卷卡逐张执行、65 项检查。
2. `naruto_enemy_ai` — SEQ/WEIGHT/PHASE、白/佩恩/团藏/带土/辉夜，33 项检查。
3. `naruto_cli_smoke` — Python 常驻 subprocess JSON 桥。
4. `naruto_campaign_unit` — 13 项战役逻辑检查（地图/休整/商店/事件/秘宝/难度/Chaos/存档/无尽缩放）。
5. `naruto_campaign_engine` — 战役层真实调用 C++ CLI 进行战斗。
6. `naruto_node_cli_smoke` — Node 客户端自动拉起 FastAPI，完成开局/选节点/出牌/结束回合/存档读档。
7. `naruto_tui_render` — 无 TTY 的 neo-blessed 三栏战斗布局与卡组/帮助弹窗渲染。
8. `naruto_web_smoke` — `server.js` 静态页 + `/api` 代理 + 开局/选节点/出牌/结束回合/刷新恢复。

Node 侧也可单独运行：

```powershell
cd Game/NARUTO/node_cli
npm test
npm run test:web
npm run test:tui
```

## 已知边界

- FastAPI 是可选依赖；未安装时核心战役与 CTest 仍可运行。
- Web 客户端需要 `npm install --prefix node_cli`；首次缺少 `naruto_cli.exe` 时需要 CMake + Ninja 自动构建。浏览器只访问 `127.0.0.1:3000`，所有后端请求经 Node 代理。
- 少数卡牌/事件中“记录敌方上一动作、延迟陨石、天气地形”等复杂文本使用最接近的通用原语表达；扩展 `EffectSystem` 即可继续细化，不需要改卡牌 ID 分支。
