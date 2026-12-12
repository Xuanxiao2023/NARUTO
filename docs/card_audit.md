# 232 张卡牌机械一致性审计

## 审计方法

- `data/cards.json`：逐张检查 `effects`、`requirements`、`cost_rules`、`summon`。
- `src/EffectSystem.cpp`：未注册 action 直接抛异常；未识别 condition 直接抛异常，禁止静默跳过。
- `src/BattleEngine.cpp`：检查出牌、敌方行动、回合开始、伤害、反制、抽弃牌、延迟状态。
- `data/enemies.json`：109 个敌方技能全部补齐 `attack_type` 与 `is_ranged`。
- `tests/test_battle.cpp` / `tests/test_enemy_ai.cpp`：使用前后数值断言，不再只验证“无崩溃”。

## 本轮直接修复的 23 张卡

| 卡牌 | 修复内容 |
|---|---|
| `B04 查克拉提炼` | `NEXT_CHAKRA` 在回合重置后仍会累加；未出攻击牌时实际抽牌 |
| `B05 起爆符` | 改为真实 `TRAP_EXPLOSIVE` 陷阱，触发后 10 伤害 + 2 灼烧 |
| `B12 铁蒺藜阵` | 改为真实 `TRAP_CALTROPS`，近战反伤 5、速度 -3 |
| `B16 隐身术` | `STEALTH` 闪避与 `NEXT_ATTACK_MULT` 下一击 +50% 真实生效 |
| `B18 操具·天锁` | 新增 `SEARCH_DECK`，从抽牌堆检索 2 张忍具并减费 |
| `B20 集中冥想` | 弃牌优先弃诅咒；只有弃掉诅咒才回复 5 HP |
| `UZ10 坚盾影分身` | `COUNTER_DAMAGE` 在影分身挡刀时真实反弹 6 点 |
| `UZ35 四象封印` | 改为优先弃掉手牌诅咒/废牌，而非读取不存在的状态 |
| `UZ47 封术吸印` | 真实 `ABSORB_NINJUTSU`：抵消敌方忍术、转护甲至多 25、回 1 查克拉 |
| `UZ53 飞雷神·互瞬回旋` | 消耗术式标记后使用真实 `REFLECT_ATTACK`，免疫并反弹 |
| `UZ54 时空间结界·导雷` | 真实 `ABSORB_RANGED_ULT`，拦截远程终极忍术 |
| `UZ63 凝聚自然能量` | 仙术槽真实 +40，满 100 自动进入仙人模式 |
| `UZ72 尾兽暴走·四尾` | 真实洗入 2 张 `TOKEN_WANTED` 诅咒牌 |
| `UC12 宇智波反弹` | 真实 `REFLECT_ATTACK`，反弹并免疫该次攻击 |
| `UC18 写轮眼·二勾玉` | 闪避反击改用真实 `DODGE_COUNTER` |
| `UC21 写轮眼·忍术拷贝` | 记录 `last_enemy_skill`，复制为 `COPY_*` 临时牌 |
| `UC24 狮子连弹` | 新增 `ENEMY_ATTACKED_LAST_TURN`，上回合敌人攻击后造成 16+8 |
| `UC29 魔幻·镜天地转` | 真实 `REFLECT_GENJUTSU`，只反弹敌方幻术 |
| `UC33 千鸟流` | 近战攻击者真实受到 `COUNTER_DAMAGE` 雷击反伤 |
| `UC63 须佐能乎·肋骨` | 近战攻击者真实受到 `COUNTER_DAMAGE` 反伤 |
| `UC48 黑炎荆棘盾` | 真实 `THORNS_BURN`，近战攻击者获得 5 层黑炎 |
| `SC15 秘卷·起爆阵` | 改为真实 `TRAP_EXPLOSIVE` 双陷阱 |
| `SC16 秘卷·八卦回天` | `REFLECT_PERCENT` 50% 实际反弹 |

## 前序关键修复保留

- `B14 分身术`：只加 `PHANTOM_EVASION`，不加影分身实体；闪避成功才抽牌。
- `B03 替身术`：`GUARD` 在未破甲时免疫后续负面状态。
- `UC57` / `UC58`：真实 `lost_eyes` 消耗、`exhaust`、幻术免疫穿透。
- `UC79 天碍震星`：真实 `METEOR` 延迟 45 伤害 + 眩晕。

## 已验证但未改数据的条件牌

- `B17 影手里剑` / `B24 风遁·烈风掌`：`TOOL` 历史条件真实生效。
- `UZ59 苦无回收`：从弃牌堆按 `HIRAISHIN` 标签回收。
- `UC22`：`DODGED_THIS_TURN` 真实记录。
- `SC13`：`last_played_card_id` 真实记录。
- `M2_04` / `E3_02`：敌方技能现在会真实洗入 `TOKEN_SPORE` / `TOKEN_C1` 诅咒；`TOKEN_WANTED` 等诅咒抽到时按 `on_draw` 结算惩罚。

## 测试结果

- `test_battle`：94/94
- `test_enemy_ai`：192/192
- `test_campaign`：16/16
- `test_campaign_integration`：7/7
- `ctest`：8/8
- Node web smoke：通过
