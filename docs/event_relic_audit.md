# 奇遇与秘宝效果审计

## EV01 ~ EV12（24 个选项）

| 事件 | 选项效果 | 实际落点 |
|---|---|---|
| EV01 A | 回满 HP、下一战全攻 +3 | `next_battle_mods.tag_damage.ALL` → `ALL_DAMAGE_FLAT` |
| EV01 B | 回复 20% HP | `run.hp` |
| EV02 A | 最大 HP +12、扣 15、加仙术卡 | `run.max_hp/hp` + 牌库 |
| EV02 B | 25 两 | `run.ryo` |
| EV03 A | 传说卡、最大 HP -5 | 牌库 + `run.max_hp` |
| EV03 B | 随机升级 1 张 | `CardInstance.upgraded` |
| EV04 A | 赌博 150 两/秘宝或清空金币 | `gamble` |
| EV04 B | 花 50 两删 1 张牌 | `remove_card` |
| EV05 A | R17 + 2 张细胞排异 | `_add_relic` + `TOKEN_CELL` |
| EV05 B | 通灵升级 | `flags.summon_upgrade` → `SUMMON_EXTRA_ACTION` |
| EV06 A | UZ43、稀有秘宝、扣 30% HP | 牌库 + 秘宝 + HP |
| EV06 B | 回 15 HP、清诅咒 | HP + 移除 `TOKEN_*` |
| EV07 A | 高级飞雷神卡、永久速度 +3 | 牌库 + `permanent_speed` |
| EV07 B | 下一战初始手牌 +2 | `next_battle_mods.draw` |
| EV08 A | 60 两升级忍具 | `upgrade_tag=TOOL` |
| EV08 B | 2 张忍具 | 牌库 |
| EV09 A | 100 两 + 秘卷 | 金币 + `scrolls` |
| EV09 B | 回复 35% HP | `run.hp` |
| EV10 A | 体术永久 +2 | `permanent_tag_damage.TAIJUTSU` |
| EV10 B | 忍具永久 +2 | `permanent_tag_damage.TOOL` |
| EV11 A | 精英战、奖励翻倍 | `elite_encounter` + `double_next_reward` |
| EV11 B | 删 1 张牌 | `remove_card` |
| EV12 A | 核心形态牌费用 -1 | `form_cost_deltas` → `BattleSetup.cardCostDeltas` |
| EV12 B | 每回合保留 1 点未用查克拉 | `retain_chakra_cap` → C++ `retainedChakra_` |

## R01 ~ R20

| 秘宝 | 实际效果 |
|---|---|
| R01 | 开局 `gain_block(10)` |
| R02 | 商店 7 折；休息回复 +10（R02 硬编码） |
| R03 | 开局额外抽 2 |
| R04 | `TAIJUTSU_FLAT` / `TOOL_FLAT` +2 |
| R05 | `BURN_BONUS` +1 |
| R06 | `PARALYZE_DAMAGE` +15% |
| R07 | `FIRST_BIG_HIT_HALVE`，首次 >20 伤害减半 |
| R08 | 开局敌人 `HIRAISHIN_MARK` 1 |
| R09 | 分身上限 +2、`CLONE_VOLLEY_BONUS` +2 |
| R10 | `SEAL_HEAL` 5 |
| R11 | `DODGE_COUNTER` 6 |
| R12 | `BLINDNESS_RECOVERY` 每回合清 1 层/回 3 |
| R13 | `NINJUTSU_FLAT` +4（五遁通用） |
| R14 | 每回合 +1 查克拉；最大 HP -10 |
| R15 | 通灵栏位 +1、持续 +1 |
| R16 | 秘卷槽 +1、`SCROLL_CD_REDUCTION` 1 |
| R17 | 最大 HP +25、`HEAL_PER_TURN` 5、`POISON_IMMUNE` |
| R18 | 残血时 `LOW_HP_CHAKRA` 1、`LOW_HP_DAMAGE` 5 |
| R19 | `ULTIMATE_DISCOUNT` 首次 ≥3 费 -1 |
| R20 | `CHEAT_DEATH`，致死变 1 HP +15 护甲 |
