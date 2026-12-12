# NARUTO Local Web Client

从 `Game/NARUTO` 运行：

```powershell
npm install --prefix node_cli
node node_cli/server.js

# 或 Windows 一键
.\play.bat
```

服务会自动：

- 检测已有 `127.0.0.1:8000` FastAPI；没有则检查/构建 `build/naruto_cli.exe`，
  并后台启动 `python python/campaign_manager.py`。
- 在 `127.0.0.1:3000` 提供 `public/` 静态单页。
- 将浏览器发往 `/api/*` 的请求代理到 `127.0.0.1:8000`，避免 CORS。
- 自动打开默认浏览器；关闭终端时先关闭页面服务，再只清理由本进程启动的
  Python 后端。

页面刷新会调用 `/api/runs` 恢复最近进行中的战役/战斗状态。

## 操作

- 鼠标：悬停手牌/节点查看详情；单击手牌打出、单击地图节点进入；按钮单击执行。
- 键盘：`1-9` 选手牌，`Enter` 打出/确认，`E` 结束回合，`S` 秘卷，`D` 卡组，
  `G` 词条图鉴，`?` 帮助，`Escape` 关闭弹窗。
- 所有卡牌/状态/商店/奖励/卡组/通灵/秘卷/秘宝/意图均有视口边缘防溢出 Tooltip。
- 状态属性按 `data/ui_keys.json` 中文映射显示正负变化；宇智波左栏显示 `双眼完好/独眼/双目失明`。
- 地图/奖励/营地/商店/奇遇均在右侧主面板原地切换，左侧档案常驻。

## 测试

```powershell
cd node_cli
npm test          # C++ CLI / FastAPI / 存档读档
npm run test:web  # server.js 静态页 + /api 代理 + 开局/选节点/出牌/结束回合/刷新恢复
npm run test:tui  # 旧版 TUI 的无 TTY 布局渲染测试（可选）
```

`server.js` 是主入口；`index.js` / `tui.js` 保留为旧版终端 TUI，可用
`npm run tui` 启动，但 Windows 下推荐 Web 前端。
