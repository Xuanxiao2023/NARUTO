# 动态手牌与 CardInstance

## 实例模型

`BattleEngine` 的手牌、抽牌堆、弃牌堆、消耗堆都保存 `HandCard` 实例，而不是裸 `card_id`：

```cpp
struct HandCard {
    std::string cardId;          // cards.json 中真实存在的基础定义
    int costOverride = -1;       // 绝对值覆盖，例如 UZ01 的 0
    bool temporary = false;
    std::string instanceId;      // 唯一流水号，例如 I17
    int costDelta = 0;           // 相对费用，例如 UC21 的 -1
    bool exhaustOverride = false;
    std::string displayName;     // 例如 苦无突刺(临时)
};
```

- 初始牌库在 `start()` 时逐张转成实例，因此同名卡也有不同 `instanceId`。
- 抽牌、弃牌、洗回、检索、从弃牌堆回收都移动实例本身，不按 `card_id` 重建。
- 临时牌在回合结束或打出后直接移出，不进入弃牌堆。
- `exhaustOverride` 与基础定义的 `exhaust` 合并计算。

## 费用与可打性

统一经过：

```text
effectiveCost(card, target, costOverride, costDelta)
```

再叠加卡牌自身的费用规则、本回合费用惩罚和 `nextCardFree`。

`handCardCost(index)`、`canPlayAt(index)`、`playCardAt(index)` 以及 CLI 下发的 `cost` / `playable`
都使用同一结果，不会出现“界面显示 0 费、实际按 1 费判断”的分叉。

## 出牌索引

- C++：`playCardAt(hand_index)` / `playCardByInstance(instance_id)`。
- CLI：`{"cmd":"play","hand_index":1}` 或 `{"cmd":"play","instance_id":"I17"}`。
- FastAPI：`POST /runs/{id}/battle/play` 接受 `hand_index` 与 `instance_id`。
- Web / TUI：手牌按钮发送 `hand_index`，并附带 `instance_id` 作为二次校验。

按 ID 的旧接口仍保留兼容，但只作为回退；同 ID 普通牌与临时牌不会靠“找到第一张”误打。

## 生成牌来源

| 来源 | 产物 | 费用 | 消耗 |
|---|---|---|---|
| `UZ01` | 苦无突刺(临时) | 0 | 打出即移除 |
| `UZ50` | 苦无突刺(临时) | 0 | 打出即移除 |
| `SC13` | 上一张牌(复制) | 0 | 打出即移除 |
| `UC21` | 写轮眼拷贝技能 | `cost_delta=-1` | 打出即移除 |
| `UZ72` | `TOKEN_WANTED` | 基础 | 抽到/打出触发惩罚 |
| `M2_04` / `M4_01` | `TOKEN_SPORE` | 基础 | 抽到扣查克拉 |
| `E3_02` | `TOKEN_C1` | 基础 | 抽到爆炸伤害 |
| `BOSS1_UC` | `TOKEN_CURSE` | 基础 | 抽到/打出咒印 |
| `EV05` | `TOKEN_CELL` | 基础 | 抽到/打出排异伤害 |

## 专项测试

- `UZ01`：0 查克拉下打出临时苦无，伤害 8（6 + 1 影分身协同），实例进入消耗堆而非弃牌堆。
- `UZ50`：临时苦无费用为 0。
- `SC13`：复制牌为临时、0 费、显示“(复制)”。
- `UC21`：复制技能带 `costDelta=-1`。
- 粘土炸弹：抽到 `TOKEN_C1` 立即扣血。
