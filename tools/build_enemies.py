#!/usr/bin/env python3
"""Builds data/enemies.json (16 minions, 12 elites, 9 boss variants)."""

from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "data" / "enemies.json"

enemies: list[dict] = []


def _infer_attack_type(name: str) -> str:
    if any(word in name for word in ("幻", "月读", "别天神", "精神", "魔幻")):
        return "GENJUTSU"
    if any(word in name for word in ("拳", "踢", "斩", "刀", "牙", "爪", "咬", "连弹", "掌", "突刺", "劈", "刃", "剑", "棍", "冲撞")):
        return "TAIJUTSU"
    if any(word in name for word in ("苦无", "手里剑", "起爆", "炸弹", "毒", "针", "千本", "铁蒺藜", "机关", "忍具", "风魔")):
        return "TOOL"
    return "NINJUTSU"


def _infer_ranged(name: str) -> bool:
    return any(word in name for word in (
        "水遁", "火遁", "风遁", "雷遁", "土遁", "千本", "手里剑", "苦无", "矢",
        "弹", "炮", "波", "龙", "尾兽玉", "光", "尘", "镰", "箭", "枪", "远程",
        "幻术", "幻", "投掷", "齐射",
    ))


def SK(name, effects, intent=None, **kw):
    skill = {"name": name, "intent": intent or name, "effects": effects}
    attack_type = kw.pop("attack_type", None) or _infer_attack_type(name)
    is_ranged = kw.pop("is_ranged", None)
    if is_ranged is None:
        is_ranged = _infer_ranged(name)
    skill["attack_type"] = attack_type
    skill["is_ranged"] = bool(is_ranged)
    if "ultimate" not in kw:
        damage = sum(int(e.get("value", 0)) * int(e.get("hits", 1))
                     for e in effects if e.get("action") == "DEAL_DAMAGE")
        kw["ultimate"] = damage >= 30 or any(word in name for word in ("终焉", "毁灭", "天碍", "因陀罗"))
    skill.update(kw)
    return skill


def dmg(value, hits=1, **kw):
    effect = {"action": "DEAL_DAMAGE", "value": value, "target": "PLAYER"}
    if hits != 1:
        effect["hits"] = hits
    mapping = {"ignore": "ignore_block", "true": "true_damage", "guaranteed": "guaranteed_hit",
               "scale": "scale", "per": "per_unit", "key": "scale_key", "consume": "consume_scale",
               "max_units": "max_units", "hits_scale": "hits_scale"}
    for source, target in mapping.items():
        if source in kw:
            effect[target] = kw.pop(source)
    if kw:
        raise TypeError(f"unexpected dmg kwargs: {kw}")
    return effect


def block(value):
    return {"action": "GAIN_BLOCK", "value": value, "target": "SELF"}


def heal(value):
    return {"action": "HEAL", "value": value, "target": "SELF"}


def self_damage(value):
    return {"action": "DAMAGE_SELF", "value": value, "target": "SELF"}


def status(key, stacks=1, duration=0, value=None, target="PLAYER"):
    effect = {"action": "ADD_STATUS", "key": key, "stacks": stacks, "duration": duration,
              "target": target, "debuff": True}
    if value is not None:
        effect["status_value"] = value
    return effect


def self_status(key, stacks=1, duration=0, value=None):
    return status(key, stacks, duration, value, "SELF")


def lose_chakra(value):
    return {"action": "LOSE_CHAKRA", "value": value, "target": "PLAYER"}


def gain_chakra(value):
    return {"action": "GAIN_CHAKRA", "value": value, "target": "SELF"}


def remove_clones(value=0):
    return {"action": "REMOVE_CLONES", "value": value, "target": "PLAYER"}


def dispel_self():
    return {"action": "DISPEL", "value": 0, "target": "SELF"}


def add_curse(card_id, amount=1):
    return {"action": "ADD_CURSE", "card_id": card_id, "amount": amount}


def weights(*items):
    return [{"skill": skill_id, "weight": weight} for skill_id, weight in items]


def E(enemy_id, name, act, route, kind, hp, speed, passives, skills, **kw):
    enemy = {
        "id": enemy_id,
        "name": name,
        "act": str(act),
        "route": route,
        "kind": kind,
        "hp": hp,
        "speed": speed,
        "dodge": kw.pop("dodge", 0),
        "block": kw.pop("block", 0),
        "passives": passives,
        "skills": skills,
    }
    mode = kw.pop("mode", "SEQ")
    sequence = kw.pop("sequence", [])
    weight_list = kw.pop("weights", [])
    enemy["ai"] = {"mode": mode, "sequence": sequence, "weights": weight_list}
    mechanics = kw.pop("mechanics", None)
    if mechanics:
        enemy["mechanics"] = mechanics
    phases = kw.pop("phases", None)
    if phases:
        enemy["phases"] = phases
    stages = kw.pop("stages", None)
    if stages:
        enemy["stages"] = stages
    enemy.update(kw)
    enemies.append(enemy)
    return enemy


# ---------------------------------------------------------------------------
# A. MINIONS — Act 1
# ---------------------------------------------------------------------------
E("M1_01", "波之国浪人武士", 1, "ANY", "MINION", 40, 8, [], {
    "S1": SK("乱刀斩", [dmg(7)]),
    "S2": SK("架刀防御", [block(8)]),
    "S3": SK("蓄力劈砍", [dmg(11)], intent="蓄力劈砍 11伤"),
}, sequence=["S1", "S2", "S3"])

E("M1_02", "雾隐暗杀下忍", 1, "ANY", "MINION", 36, 14, ["开局15%闪避"], {
    "S1": SK("雾中千本", [dmg(4, hits=2)]),
    "S2": SK("水分身", [block(6), self_status("DODGE", 1, 1, 15)]),
    "S3": SK("背后偷袭", [dmg(10)]),
}, dodge=15, sequence=["S1", "S2", "S3"])

E("M1_03", "草忍毒术师", 1, "ANY", "MINION", 42, 10, ["攻击附带中毒"], {
    "S1": SK("毒苦无", [dmg(5), status("POISON", 2)]),
    "S2": SK("毒雾喷射", [dmg(4), status("WEAKEN", 1, 1)]),
}, sequence=["S1", "S2"])

E("M1_04", "音忍侦察兵", 1, "ANY", "MINION", 45, 12, ["音波干扰"], {
    "S1": SK("苦无投掷", [dmg(6)]),
    "S2": SK("响鸣穿", [dmg(7, ignore=True), status("SPEED", 1, 1, -4)]),
}, sequence=["S1", "S2"])

# ---------------------------------------------------------------------------
# A. MINIONS — Act 2
# ---------------------------------------------------------------------------
E("M2_01", "砂隐傀儡师", 2, "ANY", "MINION", 78, 11, ["开局自带12护甲"], {
    "S1": SK("机关毒针", [dmg(8), status("POISON", 3)]),
    "S2": SK("傀儡修补", [block(15)]),
    "S3": SK("机巧连击", [dmg(6, hits=3)]),
}, block=12, sequence=["S1", "S2", "S3"])

E("M2_02", "咒印实验体(暴走)", 2, "ANY", "MINION", 88, 13, ["每回合结束自身攻击+2"], {
    "S1": SK("狂爪撕咬", [dmg(12)]),
    "S2": SK("咒印激发", [self_status("ALL_DAMAGE_FLAT", 1, 9, 10), self_damage(5)]),
    "S3": SK("重砸", [dmg(18)]),
}, sequence=["S1", "S2", "S3"])

E("M2_03", "木叶叛忍小队", 2, "ANY", "MINION", 82, 15, ["团队配合"], {
    "S1": SK("豪火球", [dmg(9), status("BURN", 3)]),
    "S2": SK("替身阵", [block(12)]),
    "S3": SK("手里剑齐射", [dmg(5, hits=3)]),
}, sequence=["S1", "S2", "S3"])

E("M2_04", "白绝侦查体", 2, "ANY", "MINION", 75, 10, ["受到木遁/火遁伤害+25%"], {
    "S1": SK("孢子寄生", [dmg(4), status("SPORE", 1, 3), add_curse("TOKEN_SPORE", 1)]),
    "S2": SK("潜地突袭", [dmg(14)]),
}, sequence=["S1", "S2"])

# ---------------------------------------------------------------------------
# A. MINIONS — Act 3
# ---------------------------------------------------------------------------
E("M3_01", "雨隐精锐暗部", 3, "ANY", "MINION", 125, 16, ["免疫普通致盲"], {
    "S1": SK("如雨露千本", [dmg(5, hits=4)]),
    "S2": SK("水遁·水牢", [block(15), status("CHAKRA_LOCK", 1, 1)]),
    "S3": SK("苦无暗杀", [dmg(20)]),
}, sequence=["S1", "S2", "S3"])

E("M3_02", "地下黑市赏金猎人", 3, "ANY", "MINION", 135, 14, ["起爆符护身"], {
    "S1": SK("爆破苦无", [dmg(16), status("BURN", 4)]),
    "S2": SK("赏金铁链", [dmg(12), status("ROOT", 1, 1)]),
    "S3": SK("金遁护甲", [block(22)]),
}, mode="WEIGHT", weights=weights(("S1", 40), ("S2", 30), ("S3", 30)))

E("M3_03", "天秤重吾原型体", 3, "ANY", "MINION", 150, 12, ["每次受击永久+1攻击"], {
    "S1": SK("活塞拳蓄力", [block(25), self_status("CHARGE", 1, 1)]),
    "S2": SK("喷射重拳", [dmg(28)]),
    "S3": SK("狂乱连打", [dmg(10, hits=2)]),
}, sequence=["S1", "S2", "S3"])

E("M3_04", "木叶“根”部暗杀者", 3, "ANY", "MINION", 130, 18, ["免疫幻术"], {
    "S1": SK("瞬身连斩", [dmg(9, hits=2)]),
    "S2": SK("封印符", [status("CARD_COST_UP", 1, 1)]),
    "S3": SK("必杀一刀", [dmg(22, ignore=True)]),
}, sequence=["S1", "S2", "S3"], mechanics={"immune_genjutsu": True})

# ---------------------------------------------------------------------------
# A. MINIONS — Act 4
# ---------------------------------------------------------------------------
E("M4_01", "强化版白绝大军", 4, "ANY", "MINION", 185, 15, ["群体再生"], {
    "S1": SK("孢子大爆发", [dmg(12), status("SPORE", 2, 3), add_curse("TOKEN_SPORE", 1)]),
    "S2": SK("人海围殴", [dmg(9, hits=3)]),
}, sequence=["S1", "S2"], mechanics={"heal_per_turn": 10})

E("M4_02", "秽土转生·无名上忍", 4, "ANY", "MINION", 195, 18, ["不死之身：首次致命保留1HP"], {
    "S1": SK("五遁连弹", [dmg(12, hits=2), status("BURN", 3)]),
    "S2": SK("禁术偷袭", [dmg(28)]),
}, mode="WEIGHT", weights=weights(("S1", 50), ("S2", 50)),
   mechanics={"first_fatal_survive": True})

E("M4_03", "十尾分裂体(小型)", 4, "ANY", "MINION", 220, 14, ["免疫幻术与流血"], {
    "S1": SK("尖刺齐射", [dmg(8, hits=4)]),
    "S2": SK("兽爪拍击", [dmg(26)]),
    "S3": SK("吞噬硬化", [block(30)]),
}, sequence=["S1", "S2", "S3"], mechanics={"immune_genjutsu": True})

E("M4_04", "十尾分裂体(大型巨兽)", 4, "ANY", "MINION", 240, 10, ["每回合末恢复15护甲"], {
    "S1": SK("蓄力凝缩查克拉", [block(20), self_status("CHARGE", 1, 1)]),
    "S2": SK("小型尾兽炮", [dmg(38, guaranteed=True)]),
}, sequence=["S1", "S2"], mechanics={"block_per_turn": 15})

# ---------------------------------------------------------------------------
# B. ELITES
# ---------------------------------------------------------------------------
E("E1_01", "桃地再不斩", 1, "ANY", "ELITE", 95, 14, ["雾隐之术：前2回合闪避+40%"], {
    "S1": SK("雾隐潜伏", [block(10), self_status("DODGE", 1, 1, 20)]),
    "S2": SK("斩首大刀挥砍", [dmg(14), status("BLEED", 2)]),
    "S3": SK("水遁·大瀑布", [dmg(20)]),
}, dodge=25, sequence=["S1", "S2", "S3"])

E("E1_02", "音忍·托斯(音波)", 1, "ANY", "ELITE", 88, 13, ["攻击穿透50%护甲"], {
    "S1": SK("响鸣穿", [dmg(10, ignore=True)]),
    "S2": SK("震荡耳膜", [dmg(8), status("STUN", 1, 1)]),
}, sequence=["S1", "S2"])

E("E1_03", "鬼鲛(30%象转分身)", 1, "ANY", "ELITE", 105, 13, ["鲛肌削蓝"], {
    "S1": SK("水遁·爆水冲波", [dmg(11), block(15)]),
    "S2": SK("鲛肌重击", [dmg(14), lose_chakra(1)]),
}, sequence=["S1", "S2"])

E("E2_01", "日向宁次", 2, "ANY", "ELITE", 150, 18, ["回天反制：奇数回合反弹30%"], {
    "S1": SK("八卦空掌", [dmg(14)]),
    "S2": SK("八卦六十四掌", [dmg(4, hits=5), status("CHAKRA_LOCK", 2, 1)]),
    "S3": SK("回天", [block(20)]),
}, sequence=["S1", "S2", "S3"])

E("E2_02", "君麻吕(地之咒印)", 2, "ANY", "ELITE", 165, 16, ["尸骨脉：物理伤害-30%"], {
    "S1": SK("柳之舞", [dmg(8, hits=2)]),
    "S2": SK("椿之舞", [dmg(16), status("BLEED", 2)]),
    "S3": SK("早蕨之舞", [dmg(28), block(40)]),
}, sequence=["S1", "S2"], mechanics={"physical_reduction": 30, "block_per_turn": 8},
   phases=[{"threshold": 35, "name": "早蕨之舞", "mode": "SEQ", "sequence": ["S3"]}])

E("E2_03", "赤砂之蝎(绯流琥)", 2, "ANY", "ELITE", 155, 14, ["开局40点傀儡护甲"], {
    "S1": SK("义手千本", [dmg(5, hits=4), status("POISON", 2)]),
    "S2": SK("三代风影铁砂", [dmg(22), block(18)]),
}, block=40, sequence=["S1", "S2"])

E("E3_01", "角都(五颗心脏)", 3, "ANY", "ELITE", 260, 15, ["地怨虞：阶段切换"], {
    "S1": SK("风遁·压害", [dmg(24)]),
    "S2": SK("雷遁·伪暗", [dmg(22, ignore=True), status("PARALYZE", 2, 2)]),
    "S3": SK("火遁·头刻苦", [dmg(18), status("BURN", 6)]),
    "S4": SK("触手硬化", [block(25)]),
}, mode="WEIGHT", weights=weights(("S1", 28), ("S2", 24), ("S3", 24), ("S4", 24)),
   stages=[
       {"name": "风之心", "hp": 65, "mode": "WEIGHT", "weights": weights(("S1", 50), ("S4", 50))},
       {"name": "雷之心", "hp": 65, "mode": "WEIGHT", "weights": weights(("S2", 50), ("S4", 50))},
       {"name": "火之心", "hp": 65, "mode": "WEIGHT", "weights": weights(("S3", 50), ("S4", 50))},
       {"name": "土之心", "hp": 65, "mode": "SEQ", "sequence": ["S1", "S2", "S3"]},
   ])

E("E3_02", "迪达拉(艺术爆炸)", 3, "ANY", "ELITE", 240, 16, ["每次行动塞入C1粘土炸弹"], {
    "S1": SK("C2巨龙轰炸", [dmg(18), status("BOMB", 1, 3), add_curse("TOKEN_C1", 1)]),
    "S2": SK("替身闪避", [block(20), self_status("DODGE", 1, 1, 25)]),
    "S3": SK("C0·自爆", [dmg(80, true=True)]),
}, sequence=["S1", "S2"], phases=[
    {"threshold": 20, "name": "C0准备", "mode": "SEQ", "sequence": ["S3"]}
])

E("E3_03", "奇拉比(八尾牛鬼)", 3, "ANY", "ELITE", 280, 17, ["八刀流：免疫常规幻术"], {
    "S1": SK("荒缲鹭栖", [dmg(4, hits=8)]),
    "S2": SK("雷犁热刀", [dmg(26)]),
    "S3": SK("尾兽八卷", [block(30), dmg(18)]),
}, sequence=["S1", "S2", "S3"], mechanics={"immune_genjutsu": True})

E("E4_01", "志村团藏(十眼)", 4, "UCHIHA", "ELITE", 260, 16, ["伊邪那岐：5层写轮眼计数"], {
    "S1": SK("风遁·真空大玉", [dmg(22, ignore=True)]),
    "S2": SK("通灵梦貘", [block(25), status("VULNERABLE", 1, 1)]),
    "S3": SK("里四象封印警告", [dmg(30)]),
}, sequence=["S1", "S2", "S3"], mechanics={"izanagi_count": 5, "izanagi_heal": 55})

E("E4_02", "药师兜(龙地洞仙人)", 4, "ANY", "ELITE", 340, 19, ["闭眼战法：免疫幻术"], {
    "S1": SK("仙法·白激之术", [dmg(15), status("CARD_COST_UP", 1, 1)]),
    "S2": SK("仙法·无机转生", [dmg(30, true=True)]),
    "S3": SK("音忍四人众附身", [lose_chakra(2), status("POISON", 3)]),
}, sequence=["S1", "S2", "S3"], dodge=20, mechanics={"immune_genjutsu": True})

E("E4_03", "宇智波带土(面具男)", 4, "UCHIHA", "ELITE", 320, 20, ["神威虚化：偶数回合免疫"], {
    "S1": SK("焰团扇火阵", [dmg(26), status("BURN", 6)]),
    "S2": SK("黑棒突刺", [dmg(18)]),
}, sequence=["S1", "S2"], mechanics={"even_turn_intangible": True})

# ---------------------------------------------------------------------------
# C. BOSSES
# ---------------------------------------------------------------------------
E("BOSS1_UZ", "白 — 魔镜冰晶", 1, "UZUMAKI", "BOSS", 115, 14, ["魔镜冰晶：3面冰镜"], {
    "S1": SK("魔镜冰晶", [dmg(4, hits=3)]),
    "S2": SK("高速穿梭", [dmg(12), status("FROST", 1, 2)]),
    "S3": SK("死角必杀千本", [dmg(16, guaranteed=True)]),
}, sequence=["S1", "S2", "S3"], mechanics={
    "ice_mirror_count": 3, "ice_mirror_shield": 6, "ice_mirror_dodge": 10,
    "ice_refresh_every": 0,
})

E("BOSS1_UC", "大蛇丸（死亡森林伪装）", 1, "UCHIHA", "BOSS", 160, 17, ["不死蛇蜕：每回合回6HP"], {
    "S1": SK("威压凝视 + 潜影蛇手", [dmg(10), status("WEAKEN", 1, 1)]),
    "S2": SK("草薙剑延伸突刺", [dmg(16, ignore=True)]),
    "S3": SK("五行封印", [dmg(12), status("CHAKRA_LOCK", 1, 1)]),
    "S4": SK("注入天之咒印", [dmg(18), status("CURSE", 1, 2), add_curse("TOKEN_CURSE", 1)]),
}, sequence=["S1", "S2", "S3", "S4"], mechanics={"heal_per_turn": 6})

E("BOSS2_UZ", "我爱罗（半觉醒守鹤）", 2, "UZUMAKI", "BOSS", 245, 13, ["砂之绝对防御"], {
    "S1": SK("砂缚柩", [dmg(12), status("ROOT", 1, 1)]),
    "S2": SK("砂之铠甲", [block(25), self_status("CHARGE", 1, 1)]),
    "S3": SK("砂瀑送葬", [dmg(26, guaranteed=True)]),
    "S4": SK("练空弹", [dmg(26)]),
}, sequence=["S1", "S2", "S3"], mechanics={"block_per_turn": 15},
   phases=[{"threshold": 50, "name": "半守鹤暴走", "mode": "SEQ", "sequence": ["S4", "S1", "S3"]}])

E("BOSS2_UC", "漩涡鸣人（终结谷·一尾妖狐）", 2, "UCHIHA", "BOSS", 255, 18, ["妖狐外衣与分身海"], {
    "S1": SK("多重影分身 + 鸣人连弹", [dmg(6, hits=3), self_status("DODGE", 1, 1, 10)]),
    "S2": SK("妖狐之手", [dmg(15, guaranteed=True), heal(12)]),
    "S3": SK("朱红螺旋丸", [dmg(28), {"action": "LOSE_BLOCK", "value": 999, "target": "PLAYER"}]),
}, sequence=["S1", "S2", "S3"], mechanics={"heal_per_turn": 12})

E("BOSS3_UZ", "佩恩六道", 3, "UZUMAKI", "BOSS", 400, 18, ["六道视野共享", "三阶段接力"], {
    "S1": SK("修罗道轰炸", [dmg(20)]),
    "S2": SK("饿鬼道吸印", [block(15), status("WEAKEN", 1, 1)]),
    "S3": SK("地狱道回血", [heal(15), block(15)]),
    "S4": SK("畜生道通灵", [dmg(16), block(15)]),
    "S5": SK("万象天引 + 黑棒", [dmg(24, guaranteed=True), status("ROOT", 1, 1)]),
    "S6": SK("神罗天征预备", [block(35), self_status("REFLECT", 1, 1)], set_reflect=True),
    "S7": SK("神罗天征", [dmg(30), remove_clones(0)]),
}, stages=[
    {"name": "修罗 + 饿鬼", "hp": 160, "mode": "SEQ", "sequence": ["S1", "S2"]},
    {"name": "地狱 + 畜生", "hp": 120, "mode": "SEQ", "sequence": ["S3", "S4"]},
    {"name": "天道", "hp": 200, "mode": "SEQ", "sequence": ["S5", "S6", "S7"]},
], mechanics={"damage_reduction": 0})

E("BOSS3_UC", "宇智波鼬（须佐能乎降临）", 3, "UCHIHA", "BOSS", 380, 20, ["八咫镜减伤30%", "病重每回合-15HP"], {
    "S1": SK("幻术·月读", [dmg(20, true=True), status("CARD_COST_UP", 1, 1)]),
    "S2": SK("天照", [dmg(15), status("AMATERASU", 5)]),
    "S3": SK("须佐能乎·十拳剑", [dmg(34), block(30), status("SEAL", 1, 1)]),
}, sequence=["S1", "S2", "S3"], mechanics={"damage_reduction": 30, "self_damage_per_turn": 15},
   dodge=15)

E("BOSS4_ALL", "大筒木辉夜（始球空间）", 4, "ALL", "BOSS", 560, 22, ["免疫幻术与毒", "天之御中"], {
    "S1": SK("八十神空击", [dmg(12, hits=3)]),
    "S2": SK("共杀灰骨", [dmg(18), status("DECAY", 1, 3)]),
    "S3": SK("空间转换 + 吸收查克拉", [heal(25), block(35)]),
    "S4": SK("膨胀求道玉", [dmg(90, true=True)]),
}, sequence=["S1", "S2", "S3"], mechanics={
    "immune_genjutsu": True, "space_rotation_every": 3,
    "spaces": ["LAVA", "ICE", "GRAVITY"], "lava_damage": 10,
}, phases=[{"threshold": 25, "name": "膨胀求道玉", "mode": "SEQ", "sequence": ["S4"]}])

E("BOSS4_TRUE_UZ", "终结谷·宇智波佐助（轮回眼完全体须佐）", 4, "UZUMAKI", "BOSS", 620, 24, ["每2回合恢复须佐护甲", "因陀罗之矢"], {
    "S1": SK("天手力", [block(35), dmg(20)]),
    "S2": SK("因陀罗之矢", [dmg(60, ignore=True)]),
    "S3": SK("完全体须佐斩击", [dmg(38)]),
}, sequence=["S1", "S2", "S3"], mechanics={"block_per_turn": 35, "damage_reduction": 15})

E("BOSS4_TRUE_UC", "终结谷·漩涡鸣人（六道九喇嘛）", 4, "UCHIHA", "BOSS", 640, 23, ["求道玉防御", "六道影分身齐射"], {
    "S1": SK("六道影分身", [dmg(24), self_status("DODGE", 1, 1, 15)]),
    "S2": SK("六道·超大玉螺旋手里剑", [dmg(58, ignore=True)]),
    "S3": SK("求道玉防御", [block(30)]),
}, sequence=["S1", "S2", "S3"], mechanics={"damage_reduction": 25, "immune_genjutsu": True})

# ---------------------------------------------------------------------------
# Emit
# ---------------------------------------------------------------------------
ids = [enemy["id"] for enemy in enemies]
if len(ids) != len(set(ids)):
    raise SystemExit("duplicate enemy ids")
if len(enemies) != 37:
    raise SystemExit(f"expected 37 enemies, built {len(enemies)}")

OUT.parent.mkdir(parents=True, exist_ok=True)
OUT.write_text(json.dumps({"schema_version": 1, "enemies": enemies}, ensure_ascii=False, indent=2) + "\n",
               encoding="utf-8")
print(f"wrote {OUT} with {len(enemies)} enemies")
