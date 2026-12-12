#!/usr/bin/env python3
"""Rewrite every previously templated glossary entry with concrete rules."""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PATH = ROOT / "data" / "glossary.json"

NAMES = {
    "BIJUU_PER_TURN": "每回合尾兽槽",
    "BIND": "束缚",
    "LOST_SANITY": "失去理智",
    "REFLECT": "受击反伤",
}

DESCRIPTIONS = {
    "ALL_DAMAGE_FLAT": "全伤害加成：你造成的每一段伤害额外增加当前数值；多段攻击逐段生效，持续到状态结束。",
    "ALL_ELEMENT_SHIELD": "五遁护盾：受到攻击时按当前数值的百分比减伤，100 为完全免疫；对物理、忍术与忍具伤害都生效。",
    "AMATERASU": "黑炎：回合结束时每层造成 1 点无视护甲的真实火焰伤害，层数不会自然消退，只能被特殊净化剥离。",
    "BIJUU_CORROSION": "尾兽腐蚀：每层使目标受到的伤害提高对应百分比，由尾兽/腐蚀类技能施加。",
    "BIJUU_PER_TURN": "每回合尾兽槽：回合开始时自动增加等量尾兽槽，用于尾兽化与尾兽玉。",
    "BIJUU_RAGE": "尾兽槽：范围 0~100；通过尾兽技能或 GAIN_BIJUU 累积，达到阈值后解锁尾兽玉/暴走。",
    "BIND": "束缚：速度降低且无法闪避；被束缚的目标受到火遁伤害时该段伤害翻倍。",
    "BLEED": "流血：回合结束时按层数受到无视护甲的真实伤害。",
    "BLOCK_PER_TURN": "每回合护甲：回合开始时自动获得等于当前层数的护甲。",
    "BLOCK_RETENTION": "护甲保留：回合开始时按当前百分比保留上回合剩余护甲，100 为完全保留。",
    "BOMB": "粘土炸弹：E3_02 等施加的爆破标记；抽到 C1 粘土炸弹诅咒时立刻受到 10 点爆炸伤害。",
    "CARD_COST_UP": "手牌加费：本回合每张手牌的费用额外增加当前数值，并与卡牌自身费用规则叠加。",
    "CHAKRA_PER_TURN": "每回合查克拉：回合开始时额外获得等量查克拉，之后受最大查克拉限制。",
    "CHARGE": "蓄力：记录蓄力层数，供消耗蓄力的卡牌读取；层数越高，下一次蓄力攻击或防御的收益越高。",
    "CHEAT_DEATH": "锁血：受到致死伤害时消耗此状态，保留 1 HP 并获得 15 点护甲；R20 火影斗笠每局一次。",
    "CLONE_DEFENSE": "分身防御：每个影分身实体优先吸收一段攻击伤害，多段攻击逐段消耗分身。",
    "CONFUSE": "混乱：控制类状态；目标行动时跳过攻击或攻击自身，可被控制免疫抵消。",
    "CONTROL_IMMUNITY": "控制免疫：免疫眩晕、定身、封印、混乱与恐惧等控制状态。",
    "COUNTER_DAMAGE": "反伤：敌方攻击你并造成伤害时，立即对敌方造成等于当前数值的固定反伤。",
    "CRIT_CHANCE": "暴击率：提高暴击判定概率；暴击时该段伤害按暴击倍率结算，供 UZ38/UC72 等卡牌使用。",
    "CURSE": "咒印：大蛇丸天之咒印的层数记录；可被净化或封印类卡牌清除，并作为诅咒牌联动条件。",
    "DAMAGE_TAKEN_MULT": "承伤修正：受到的伤害按 (100+当前数值)% 结算；正数加伤，负数减伤。",
    "DECAY": "腐朽：回合结束时每层造成 2 点无视护甲的真实伤害，持续到层数耗尽。",
    "DODGE": "闪避：按当前数值的百分比提高闪避率，与基础闪避、速度差叠加。",
    "DOUBLE_NEXT_DOUJUTSU": "双重瞳术：本回合下一张瞳术牌额外释放一次，不额外支付查克拉。",
    "DRAW_PER_TURN": "每回合抽牌：回合开始时额外抽等于当前数值的牌。",
    "ETERNAL_MANGEKYO": "永恒万花筒：免疫失明度增长并清零失明；写轮眼/万花筒卡牌不再受失明封印。",
    "EXPLOSIVE_TRAP": "起爆陷阱（旧标记）：记录起爆符类陷阱；实际伤害由 TRAP_EXPLOSIVE 结算。",
    "EXTRA_CLONE_ATTACK": "分身追击：每个影分身的回合末齐射额外增加当前数值伤害。",
    "FEAR": "恐惧：你造成的伤害降低 35%；与虚弱同类，只取一次 65% 伤害倍率。",
    "FULL_SUSANOO": "完全体须佐：须佐能乎的进阶形态标记；解锁完全体技能并作为须佐联动条件。",
    "GUARD": "替身守护：本回合下一次受到攻击且护甲未被击破时，免疫该次攻击附带的负面状态；护甲被击破后消耗。",
    "HEAL_PER_TURN": "每回合回复：回合开始时恢复等于当前层数的 HP。",
    "HIRAISHIN_FREE": "飞雷神零费：本回合下一次 [飞雷神] 卡牌费用变为 0，打出后消耗。",
    "KCM": "九尾查克拉模式：尾兽查克拉外衣；提供额外查克拉、速度与首击闪避，并压制部分尾兽暴走代价。",
    "LIGHTNING_BOOST": "雷遁强化：你的雷遁卡牌每段伤害额外增加当前数值。",
    "LIGHTNING_ENCHANT": "雷遁附魔：你的雷遁卡牌每段伤害额外增加当前数值，与雷遁强化叠加。",
    "LOST_SANITY": "失去理智：尾兽暴走代价标记；UZ72 会洗入通缉令，抽到扣 6 HP；八卦封印可清除。",
    "MANGEKYO": "万花筒写轮眼：解锁天照、月读、须佐等卡牌；使用万花筒会积累失明度。",
    "METEOR": "天碍震星：延迟陨石；下回合开始对敌方造成当前数值伤害并眩晕 1 回合。",
    "MIST": "雾隐：使自身闪避率提高 25%，持续到状态结束。",
    "NATURE_PER_TURN": "每回合仙术槽：回合开始时自动增加等量自然能量，满 100 进入仙人模式。",
    "NEXT_ATTACK_MULT": "下一击倍率：下一张攻击牌伤害按 (100+当前数值)% 结算，结算后消耗。",
    "NEXT_RASENGAN_BREAK": "螺旋丸破甲：下一张名称含[螺旋丸]的攻击直接无视护甲，结算后消耗。",
    "NINJUTSU_FLAT": "忍术强化：每段忍术伤害额外增加当前数值。",
    "PHANTOM_DRAW": "幻影抽牌：本回合每次成功闪避敌方攻击时立即抽 1 张牌。",
    "REFLECT": "受击反伤：敌方攻击你时，按当前百分比的伤害反弹给敌方；不消耗层数。",
    "REFLECT_GENJUTSU": "幻术反射：敌方幻术攻击你时完全免疫，并按当前百分比反弹该次伤害；触发后消耗。",
    "REFLECT_PERCENT": "伤害反弹：受到攻击时按当前百分比反弹伤害，同时自身仍承受原伤害。",
    "RINNEGAN": "轮回眼：解锁神罗天征、万象天引、地爆天星等轮回眼卡牌，并强化六道系效果。",
    "RINNEGAN_SHADOW": "轮墓影子：轮回眼专属影子计数；用于轮墓边狱等卡牌的追加攻击与防御。",
    "SAGE_MODE": "仙人模式：仙术槽满 100 自动进入；全伤害 +8、护甲穿透 +50%，并免疫风遁自伤。",
    "SELF_DAMAGE_PER_TURN": "每回合自损：回合结束时受到等于当前层数的真实伤害。",
    "SHADOW_TRAINING": "影分身修行：影分身训练标记；用于强化影分身相关卡牌与齐射。",
    "SIX_PATHS": "六道之力：十尾/六道形态标记；解锁六道系卡牌并强化全属性。",
    "SPELL_IMMUNITY": "忍术免疫：免疫敌方施加的忍术/幻术类负面状态。",
    "SPORE": "孢子寄生：回合结束时每层造成 2 点真实伤害；M2_04/M4_01 会同时洗入孢子诅咒。",
    "SUMMON_EXTRA_ACTION": "通灵追加行动：回合末通灵兽的协同技额外执行一次。",
    "SUSANOO": "须佐能乎：解锁须佐卡牌并获得护甲/免控；完全体需要 FULL_SUSANOO。",
    "TAIJUTSU_FLAT": "体术强化：每段体术伤害额外增加当前数值。",
    "WEAKEN": "虚弱：你造成的伤害降低 35%；与恐惧同类，只取一次 65% 伤害倍率。",
    "BLINDNESS_RECOVERY": "失明恢复：每回合自动移除 1 层失明；没有失明时回复 3 HP（R12）。",
    "BURN_BONUS": "灼烧强化：施加灼烧或黑炎时额外增加当前层数。",
    "CLONE_VOLLEY_BONUS": "分身齐射强化：每个影分身的回合末齐射伤害额外增加当前数值。",
    "DODGE_COUNTER": "闪避反击：成功闪避敌方攻击时，对敌方造成等于当前数值的无视护甲伤害。",
    "FIRST_BIG_HIT_HALVE": "首次重击减半：每场战斗第一次受到超过 20 点的单次伤害时，该次伤害减半并消耗。",
    "GRAVITY_SPACE": "超重力空间：辉夜空间；体术与忍具伤害减半，速度降为 1。",
    "ICE_SPACE": "冰雪空间：辉夜空间；手牌费用 +1，受击时有几率被定身。",
    "LAVA_SPACE": "熔岩空间：辉夜空间；双方回合结束时受到 10 点灼烧伤害。",
    "LOW_HP_CHAKRA": "残血查克拉：HP 低于 50% 时，回合开始额外获得当前数值查克拉。",
    "LOW_HP_DAMAGE": "残血增伤：HP 低于 50% 时，每段伤害额外增加当前数值。",
    "OPEN_GATE": "开门：八门遁甲状态；视同残血触发部分增伤条件。",
    "PARALYZE_DAMAGE": "麻痹增伤：目标处于麻痹时，你的伤害额外提高当前百分比。",
    "POISON_IMMUNE": "毒免疫：免疫中毒状态以及中毒持续伤害。",
    "SCROLL_CD_REDUCTION": "秘卷冷却缩减：秘卷使用后的冷却减少当前数值回合，最低为 1。",
    "SEAL_HEAL": "封印回复：打出 [封印] 卡牌时回复等于当前数值的 HP。",
    "TOOL_FLAT": "忍具强化：每段忍具伤害额外增加当前数值。",
    "ULTIMATE_DISCOUNT": "终极减费：每场战斗第一次打出费用≥3 的终极忍术时，费用 -1。",
    "ABSORB_NINJUTSU": "封术吸印：抵消下一次敌方忍术伤害，将最多 25 点转化为护甲并 +1 查克拉；触发后消耗。",
    "ABSORB_RANGED_ULT": "导雷结界：抵消下一次敌方远程终极忍术；触发后消耗。",
    "TRAP_EXPLOSIVE": "起爆符陷阱：敌方攻击触发，造成当前数值伤害并附加 2 层灼烧；消耗 1 层。",
    "TRAP_CALTROPS": "铁蒺藜阵：敌方近战攻击触发，反伤 5 并使其速度 -3，持续 2 回合。",
    "THORNS_BURN": "黑炎荆棘：敌方近战攻击你时，攻击者获得 5 层黑炎；持续 1 回合。",
    "REFLECT_ATTACK": "攻击反弹：完全免疫并反弹下一次敌方攻击（按当前百分比），触发后消耗。",
}


def main() -> None:
    data = json.loads(PATH.read_text(encoding="utf-8"))
    changed = 0
    for entry in data["entries"]:
        key = entry["key"]
        if key in NAMES:
            entry["name"] = NAMES[key]
        if key in DESCRIPTIONS:
            entry["description"] = DESCRIPTIONS[key]
            changed += 1
    PATH.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"rewrote {changed} glossary descriptions")


if __name__ == "__main__":
    main()
