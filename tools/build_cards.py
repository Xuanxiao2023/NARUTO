#!/usr/bin/env python3
"""Builds data/cards.json from compact, reviewable Python definitions.

The runtime never imports Python: this script is a content-authoring convenience
only. Every emitted effect is a declarative primitive understood by
EffectSystem.cpp.
"""

from __future__ import annotations

import json
from pathlib import Path

from card_descriptions import DESCRIPTIONS, derive_keywords

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "data" / "cards.json"

cards: list[dict] = []


def C(card_id, name, clan, cost, card_type, element, tags, effects, **kw):
    """Append one card definition."""
    upper_tags = [str(t).upper().replace("-", "_").replace(" ", "_") for t in tags]
    if element not in ("NONE",) and element not in upper_tags:
        upper_tags.append(element)
    card = {
        "id": card_id,
        "name": name,
        "clan": clan,
        "cost": cost,
        "type": card_type,
        "element": element,
        "tags": upper_tags,
        "unlock_tier": kw.pop("unlock_tier", 1),
        "effects": effects,
        "description": kw.pop("description", DESCRIPTIONS.get(card_id, "")),
    }
    card.update(kw)
    card["keywords"] = derive_keywords(card)
    cards.append(card)
    return card


def dmg(value=0, hits=1, **kw):
    effect = {"action": "DEAL_DAMAGE", "value": value}
    if hits != 1:
        effect["hits"] = hits
    mapping = {
        "target": "target",
        "ignore": "ignore_block",
        "guaranteed": "guaranteed_hit",
        "true": "true_damage",
        "scale": "scale",
        "per": "per_unit",
        "key": "scale_key",
        "consume": "consume_scale",
        "max_units": "max_units",
        "hits_scale": "hits_scale",
        "multiplier": "multiplier",
        "bypass_clones": "bypass_clones",
    }
    for source, target in mapping.items():
        if source in kw:
            effect[target] = kw.pop(source)
    conds = kw.pop("conds", None)
    if conds:
        effect["conditions"] = conds
    if kw:
        raise TypeError(f"unexpected dmg options: {kw}")
    return effect


def block(value, target="SELF", conds=None):
    effect = {"action": "GAIN_BLOCK", "value": value, "target": target}
    if conds:
        effect["conditions"] = conds
    return effect


def block_pct(value, conds=None):
    effect = {"action": "GAIN_BLOCK_PERCENT", "value": value, "target": "SELF"}
    if conds:
        effect["conditions"] = conds
    return effect


def heal(value, target="SELF", conds=None):
    effect = {"action": "HEAL", "value": value, "target": target}
    if conds:
        effect["conditions"] = conds
    return effect


def heal_pct(value, target="SELF"):
    return {"action": "HEAL_PERCENT", "value": value, "target": target}


def chakra(value, target="SELF"):
    return {"action": "GAIN_CHAKRA", "value": value, "target": target}


def max_chakra(value):
    return {"action": "GAIN_MAX_CHAKRA", "value": value, "target": "SELF"}


def max_hp(value):
    return {"action": "GAIN_MAX_HP", "value": value, "target": "SELF"}


def draw(value, conds=None):
    effect = {"action": "DRAW", "value": value}
    if conds:
        effect["conditions"] = conds
    return effect


def discard(value, prefer_curse=False):
    effect = {"action": "DISCARD", "value": value}
    if prefer_curse:
        effect["flag"] = "PREFER_CURSE"
    return effect


def search_deck(tag, count=1, cost_delta=0):
    return {"action": "SEARCH_DECK", "key": tag, "amount": count, "value": cost_delta}


def add_curse(card_id, count=1):
    return {"action": "ADD_CURSE", "card_id": card_id, "amount": count}


def copy_last_enemy_skill():
    return {"action": "COPY_LAST_ENEMY_SKILL"}


def st(key, stacks=1, duration=0, value=None, target="ENEMY", debuff=True, conds=None):
    effect = {"action": "ADD_STATUS", "key": key, "stacks": stacks, "duration": duration, "target": target,
              "debuff": debuff}
    if value is not None:
        effect["status_value"] = value
    if conds:
        effect["conditions"] = conds
    return effect


def st_force(key, stacks=1, duration=0, value=None, target="ENEMY"):
    result = st(key, stacks, duration, value, target, True)
    result["ignore_immunity"] = True
    return result


def promote(key, stacks=1, duration=0, value=None, target="SELF", conds=None):
    return st(key, stacks, duration, value, target, False, conds)


def remove(key, target="SELF"):
    return {"action": "REMOVE_STATUS", "key": key, "target": target}


def remove_negative(target="SELF", amount=0):
    effect = {"action": "REMOVE_NEGATIVE", "target": target}
    if amount > 0:
        effect["amount"] = amount
    return effect


def purge_control(target="SELF"):
    return {"action": "CLEAR_CONTROL", "target": target}


def consume_status(key, max_units=0, target="ENEMY"):
    effect = {"action": "CONSUME_STATUS", "key": key, "target": target}
    if max_units:
        effect["max_units"] = max_units
    return effect


def amplify(key, percent, target="ENEMY"):
    return {"action": "AMPLIFY_STATUS", "key": key, "value": percent, "target": target}


def dispel(include_block=True, target="ENEMY"):
    return {"action": "DISPEL", "value": 1 if include_block else 0, "target": target}


def lose_block(value=999, target="ENEMY"):
    return {"action": "LOSE_BLOCK", "value": value, "target": target}


def clone(value=1):
    return {"action": "SUMMON_CLONE", "value": value, "target": "SELF"}


def clone_cap(value=3):
    return {"action": "RAISE_CLONE_CAP", "value": value, "target": "SELF"}


def consume_clones(value=0, chakra_per=0, heal_per=0):
    effect = {"action": "CONSUME_CLONES", "value": value, "target": "SELF"}
    if chakra_per:
        effect["chakra"] = chakra_per
    if heal_per:
        effect["heal"] = heal_per
    return effect


def remove_clones(value=0):
    return {"action": "REMOVE_CLONES", "value": value, "target": "ENEMY"}


def nature(value):
    return {"action": "GAIN_NATURE", "value": value, "target": "SELF"}


def bijuu(value):
    return {"action": "GAIN_BIJUU", "value": value, "target": "SELF"}


def blind(value=1, target="SELF"):
    return {"action": "ADD_BLINDNESS", "value": value, "target": target}


def clear_blind():
    return {"action": "CLEAR_BLINDNESS", "target": "SELF"}


def eternal():
    return {"action": "ENABLE_ETERNAL_MANGEKYO", "target": "SELF"}


def izanagi(turns=3):
    return {"action": "SET_IZANAGI", "duration": turns, "target": "SELF"}


def lose_eye(amount=1):
    return {"action": "ADD_LOST_EYE", "amount": amount, "target": "SELF"}


def clear_lost_eyes():
    return {"action": "CLEAR_LOST_EYES", "target": "SELF"}


def self_damage(value, conds=None):
    effect = {"action": "DAMAGE_SELF", "value": value, "target": "SELF"}
    if conds:
        effect["conditions"] = conds
    return effect


def lose_hp(value, target="SELF"):
    return {"action": "LOSE_HP", "value": value, "target": target}


def set_hp(value, target="SELF"):
    return {"action": "SET_HP", "value": value, "target": target}


def add_card(card_id, cost=-1, temporary=False):
    effect = {"action": "ADD_CARD", "card_id": card_id, "cost_override": cost}
    if temporary:
        effect["temporary"] = True
        effect["exhaust"] = True
    return effect


def return_from_discard(key, by_tag=False):
    return {"action": "RETURN_FROM_DISCARD", "key": key, "flag": "TAG" if by_tag else "ID"}


def copy_last():
    return {"action": "COPY_LAST_CARD"}


def zero_next():
    return {"action": "ZERO_COST_NEXT"}


def flag(key, value=1):
    return {"action": "SET_FLAG", "flag": key, "value": value}


def detonate(key, per=0, max_units=0, ignore=False):
    effect = {"action": "DETONATE_STATUS", "key": key, "per_unit": per, "target": "ENEMY"}
    if max_units:
        effect["max_units"] = max_units
    if ignore:
        effect["ignore_block"] = True
    return effect


def cond(kind, key="", minimum=0, negate=False):
    result = {"type": kind, "key": key, "min": minimum}
    if negate:
        result["negate"] = True
    return result


def cost_rule(kind, key="", minimum=0, delta=0, override=None, consume_clone=False, consume_status=None):
    rule = {"type": kind, "key": key, "min": minimum}
    if override is not None:
        rule["override"] = override
    else:
        rule["delta"] = delta
    if consume_clone:
        rule["consume_clone"] = True
    if consume_status:
        rule["consume_status"] = consume_status
    return rule


def requirements(*items, any_of=False):
    result = {"requirements": list(items)}
    if any_of:
        result["require_any"] = True
    return result


def S(card_id, name, cost, tags, duration, on_summon=None, on_turn_end=None, intercept=0, hp=0, **kw):
    return C(card_id, name, "SUMMON", cost, "SUMMON", "NONE", tags, [], unlock_tier=kw.pop("unlock_tier", 2),
             summon={"duration": duration, "hp": hp, "intercept": intercept,
                     "on_summon": on_summon or [], "on_turn_end": on_turn_end or []}, **kw)


def SC(card_id, name, cooldown, effects, **kw):
    return C(card_id, name, "SCROLL", 0, "SCROLL", "NONE", ["SECRET_SCROLL"], effects, cooldown=cooldown,
             unlock_tier=kw.pop("unlock_tier", 2), **kw)


# ---------------------------------------------------------------------------
# A. BASE (40)
# ---------------------------------------------------------------------------
C("B01", "苦无突刺", "BASE", 1, "TAIJUTSU", "NONE", ["MELEE"], [dmg(6)],
  upgrade={"name": "苦无突刺+", "effects": [dmg(9)]})
C("B02", "手里剑投掷", "BASE", 1, "TOOL", "NONE", ["RANGED", "MULTI_HIT"], [dmg(3, hits=2)])
C("B03", "替身术", "BASE", 1, "NINJUTSU", "NONE", ["DEFENSE"], [block(7), promote("GUARD", 1, 1)])
C("B04", "查克拉提炼", "BASE", 0, "NINJUTSU", "NONE", ["RESOURCE"],
  [flag("NEXT_CHAKRA", 1), draw(1, [cond("ATTACKS_PLAYED_THIS_TURN", minimum=1, negate=True)])])
C("B05", "起爆符", "BASE", 1, "TOOL", "FIRE", ["TRAP"], [promote("TRAP_EXPLOSIVE", 1, 0, 10)])
C("B06", "千本投掷", "BASE", 0, "TOOL", "NONE", ["RANGED", "PIERCE"], [dmg(3, ignore=True), draw(1)])
C("B07", "烟雾弹", "BASE", 0, "TOOL", "NONE", ["EXHAUST", "BLIND"],
  [st("ACCURACY", 1, 1, -40, debuff=True)], exhaust=True)
C("B08", "闪光弹", "BASE", 1, "TOOL", "NONE", ["EXHAUST", "CONTROL"],
  [st("WEAKEN", 1, 1), remove("CHARGE", "ENEMY")], exhaust=True)
C("B09", "兵粮丸", "BASE", 0, "TOOL", "NONE", ["EXHAUST", "RESOURCE"],
  [chakra(2), heal(6)], exhaust=True)
C("B10", "特效止血药", "BASE", 1, "TOOL", "NONE", ["EXHAUST", "HEAL"],
  [heal(12), remove("BLEED")], exhaust=True)
C("B11", "风魔手里剑", "BASE", 2, "TOOL", "NONE", ["RANGED"], [dmg(14), lose_block(8)])
C("B12", "铁蒺藜阵", "BASE", 1, "TOOL", "NONE", ["TRAP"],
  [promote("TRAP_CALTROPS", 1, 2, 5)])
C("B13", "瞬身之术", "BASE", 1, "NINJUTSU", "NONE", ["MOBILITY"], [block(5), draw(1), promote("SPEED", 1, 1, 10)])
C("B14", "分身术(基础幻影)", "BASE", 1, "GENJUTSU", "NONE", ["DODGE"],
  [promote("PHANTOM_EVASION", 1, 1, 25), promote("PHANTOM_DRAW", 1, 1, 1)])
C("B15", "幻术·解", "BASE", 1, "GENJUTSU", "YIN", ["PURGE"],
  [remove_negative(), purge_control(), draw(1)])
C("B16", "隐身术", "BASE", 2, "NINJUTSU", "NONE", ["EXHAUST", "STEALTH"],
  [promote("STEALTH", 1, 1), promote("DODGE", 1, 1, 50), promote("NEXT_ATTACK_MULT", 1, 1, 50)], exhaust=True)
C("B17", "影手里剑之术", "BASE", 2, "TOOL", "NONE", ["RANGED"],
  [dmg(9), dmg(9, conds=[cond("PLAYED_TYPE_THIS_TURN", "TOOL")])])
C("B18", "操具·天锁", "BASE", 2, "TOOL", "NONE", ["DRAW"], [search_deck("TOOL", 2, -1)])
C("B19", "爬树踩水修行", "BASE", 1, "FORM", "NONE", ["PERMANENT"],
  [promote("TAIJUTSU_FLAT", 1, 0, 2), promote("NINJUTSU_FLAT", 1, 0, 2)])
C("B20", "集中冥想", "BASE", 1, "NINJUTSU", "NONE", ["DRAW"],
  [draw(2), discard(1, True), heal(5, conds=[cond("DISCARDED_CURSE")])])
C("B21", "火遁·小火球", "BASE", 1, "NINJUTSU", "FIRE", ["BURN"], [dmg(6), st("BURN", 3)])
C("B22", "火遁·灰积烧", "BASE", 2, "NINJUTSU", "FIRE", ["BURST"], [dmg(10), detonate("BURN", per=2)])
C("B23", "风遁·大突破", "BASE", 1, "NINJUTSU", "WIND", ["PIERCE"], [dmg(8), lose_block(10)])
C("B24", "风遁·烈风掌", "BASE", 1, "NINJUTSU", "WIND", ["COMBO"],
  [dmg(7), dmg(6, conds=[cond("PLAYED_TYPE_THIS_TURN", "TOOL")])])
C("B25", "雷遁·地走", "BASE", 1, "NINJUTSU", "LIGHTNING", ["CONTROL"], [dmg(7), st("PARALYZE", 1, 1)])
C("B26", "雷遁·雷球", "BASE", 2, "NINJUTSU", "LIGHTNING", ["MULTI_HIT"], [dmg(5, hits=3), st("PARALYZE", 1, 1)])
C("B27", "土遁·土流壁", "BASE", 2, "NINJUTSU", "EARTH", ["DEFENSE"],
  [block(16), promote("BLOCK_RETENTION", 1, 2, 50)])
C("B28", "土遁·心中斩首之术", "BASE", 1, "NINJUTSU", "EARTH", ["CONTROL"], [dmg(6), st("ROOT", 1, 1)])
C("B29", "土遁·土隆枪", "BASE", 2, "NINJUTSU", "EARTH", ["PIERCE"], [dmg(14, ignore=True)])
C("B30", "水遁·水乱波", "BASE", 1, "NINJUTSU", "WATER", ["PURGE"], [dmg(8), remove("BURN")])
C("B31", "水遁·雾隐之术", "BASE", 2, "NINJUTSU", "WATER", ["FIELD"],
  [promote("MIST", 1, 3), promote("SPEED", 1, 3, 5)])
C("B32", "水遁·水牢之术", "BASE", 2, "NINJUTSU", "WATER", ["CONTROL"], [dmg(8), st("WEAKEN", 2, 2)])
C("B33", "水遁·水龙弹之术", "BASE", 3, "NINJUTSU", "WATER", ["HIGH_DAMAGE"], [dmg(26), st("WEAKEN", 2, 2)])
C("B34", "木叶旋风", "BASE", 1, "TAIJUTSU", "NONE", ["MELEE"],
  [dmg(8), draw(1, [cond("TARGET_STUNNED_OR_ROOTED")])])
C("B35", "影舞叶", "BASE", 1, "TAIJUTSU", "NONE", ["STARTER"],
  [dmg(5), promote("TAIJUTSU_FLAT", 1, 1, 6)])
C("B36", "表莲华", "BASE", 2, "TAIJUTSU", "NONE", ["HIGH_DAMAGE", "COUNTER"],
  [dmg(22), st("STUN", 1, 1), self_damage(4)])
C("B37", "八门遁甲·开门", "BASE", 1, "FORM", "NONE", ["FORBIDDEN"],
  [promote("TAIJUTSU_FLAT", 1, 0, 4), promote("SPEED", 1, 0, 6), promote("SELF_DAMAGE_PER_TURN", 1, 0, 3)])
C("B38", "里莲华", "BASE", 3, "TAIJUTSU", "NONE", ["FINISHER", "EXHAUST"],
  [dmg(38), self_damage(10)], exhaust=True,
  **requirements(cond("SELF_HP_BELOW_HALF_OR_OPEN_GATE")))
C("B39", "医疗忍术·掌仙术", "BASE", 2, "NINJUTSU", "YANG", ["HEAL"], [heal(16), remove_negative(amount=1)])
C("B40", "查克拉手术刀", "BASE", 1, "TAIJUTSU", "NONE", ["PIERCE"], [dmg(8, true=True), st("BLEED", 2)])

# ---------------------------------------------------------------------------
# B. UZUMAKI 1-40
# ---------------------------------------------------------------------------
C("UZ01", "影分身之术", "UZUMAKI", 1, "NINJUTSU", "NONE", ["CLONE"],
  [clone(1), add_card("B01", 0, True)])
C("UZ02", "多重影分身之术", "UZUMAKI", 2, "NINJUTSU", "NONE", ["CLONE"],
  [clone(3), clone_cap(3), draw(2)])
C("UZ03", "分身大爆破", "UZUMAKI", 2, "NINJUTSU", "FIRE", ["CLONE", "BURST"],
  [dmg(0, per=11, scale="CLONES", consume=True, ignore=True)])
C("UZ04", "漩涡鸣人连弹", "UZUMAKI", 2, "TAIJUTSU", "NONE", ["CLONE", "MULTI_HIT"],
  [dmg(5, hits=1, hits_scale="CLONES")])
C("UZ05", "鸣人二千连弹", "UZUMAKI", 3, "TAIJUTSU", "NONE", ["CLONE", "FINISHER"],
  [dmg(0, per=8, scale="CLONES")], **requirements(cond("CLONES_AT_LEAST", minimum=3)))
C("UZ06", "分身佯攻", "UZUMAKI", 0, "TAIJUTSU", "NONE", ["CLONE"],
  [dmg(3), promote("EXTRA_CLONE_ATTACK", 1, 1, 1)])
C("UZ07", "分身伪装替身", "UZUMAKI", 1, "NINJUTSU", "NONE", ["CLONE", "DEFENSE"],
  [block(6), promote("CLONE_DEFENSE", 1, 1, 1)])
C("UZ08", "查克拉回流·分身解除", "UZUMAKI", 0, "NINJUTSU", "NONE", ["CLONE", "RESOURCE"],
  [consume_clones(2, chakra_per=1, heal_per=4)])
C("UZ09", "四面八方手里剑", "UZUMAKI", 2, "TOOL", "NONE", ["CLONE", "RANGED"],
  [dmg(4, hits=2, hits_scale="CLONES"), lose_block(5)])
C("UZ10", "坚盾影分身", "UZUMAKI", 1, "NINJUTSU", "NONE", ["CLONE", "DEFENSE"],
  [clone(1), block(8), promote("COUNTER_DAMAGE", 1, 1, 6)])
C("UZ11", "分身投掷连携", "UZUMAKI", 1, "TAIJUTSU", "NONE", ["CLONE"],
  [consume_clones(1), dmg(12), st("WEAKEN", 1, 1)])
C("UZ12", "色诱之术", "UZUMAKI", 1, "GENJUTSU", "NONE", ["EXHAUST", "CONTROL"],
  [st("STUN", 1, 1), st("WEAKEN", 2, 2)], exhaust=True)
C("UZ13", "逆后宫之术", "UZUMAKI", 2, "GENJUTSU", "NONE", ["EXHAUST", "CONTROL"],
  [st("STUN", 1, 1)], exhaust=True)
C("UZ14", "意外性 No.1", "UZUMAKI", 1, "NINJUTSU", "NONE", ["SURPRISE"], [zero_next()])
C("UZ15", "影分身·修行加速", "UZUMAKI", 1, "FORM", "NONE", ["PERMANENT"],
  [clone(1), promote("SHADOW_TRAINING", 1, 0, 1)])
C("UZ16", "水球拍破修行", "UZUMAKI", 0, "NINJUTSU", "WATER", ["CHARGE"],
  [promote("NINJUTSU_FLAT", 1, 1, 6), draw(1, [cond("CLONES_AT_LEAST", minimum=1)])])
C("UZ17", "橡胶球集中爆发", "UZUMAKI", 1, "NINJUTSU", "NONE", ["CHARGE"],
  [dmg(6), promote("NEXT_RASENGAN_BREAK", 1, 1, 1)])
C("UZ18", "螺旋丸", "UZUMAKI", 2, "NINJUTSU", "NONE", ["CORE"],
  [dmg(18)], cost_rules=[cost_rule("CLONES_AT_LEAST", minimum=1, delta=-1, consume_clone=True)])
C("UZ19", "大玉螺旋丸", "UZUMAKI", 3, "NINJUTSU", "NONE", ["HIGH_DAMAGE"],
  [dmg(32), lose_block(999), st("VULNERABLE", 2, 2)])
C("UZ20", "超大玉螺旋丸", "UZUMAKI", 4, "NINJUTSU", "NONE", ["FINISHER"],
  [dmg(48)], cost_rules=[cost_rule("SELF_HAS_STATUS", "SAGE_MODE", 1, delta=-1)])
C("UZ21", "风遁·螺旋丸", "UZUMAKI", 2, "NINJUTSU", "WIND", ["BLEED"], [dmg(22), st("BLEED", 2)])
C("UZ22", "风遁·螺旋手里剑", "UZUMAKI", 3, "NINJUTSU", "WIND", ["PIERCE", "COUNTER"],
  [dmg(38, ignore=True), st("BLEED", 4), self_damage(6, conds=[cond("SELF_HAS_STATUS", "SAGE_MODE", negate=True)])])
C("UZ23", "迷你螺旋手里剑", "UZUMAKI", 1, "NINJUTSU", "WIND", ["FLEX", "PIERCE"],
  [dmg(16, ignore=True), st("BLEED", 2)],
  **requirements(cond("SAGE_MODE"), cond("KCM_MODE"), cond("CLONES_AT_LEAST", minimum=1), any_of=True),
  cost_rules=[cost_rule("CLONES_AT_LEAST", minimum=1, delta=0, consume_clone=True)])
C("UZ24", "行星螺旋丸", "UZUMAKI", 3, "NINJUTSU", "NONE", ["MULTI_HIT"], [dmg(10, hits=4)])
C("UZ25", "螺旋吸丸", "UZUMAKI", 2, "NINJUTSU", "NONE", ["CONTROL"], [dmg(16), remove("DODGE", "ENEMY"), st("ROOT", 1, 1)])
C("UZ26", "螺旋乱丸", "UZUMAKI", 2, "NINJUTSU", "NONE", ["CLONE"],
  [dmg(0, per=12, scale="CLONES", consume=True, max_units=3)])
C("UZ27", "风遁·蛤蟆铁炮", "UZUMAKI", 2, "NINJUTSU", "WIND", ["COMBO"],
  [dmg(16), dmg(16, conds=[cond("SUMMON_ACTIVE_TAG", "TOAD")])])
C("UZ28", "太极螺旋丸", "UZUMAKI", 3, "NINJUTSU", "YANG", ["RESONANCE"],
  [dmg(28), dmg(17, conds=[cond("PLAYED_TAG_THIS_TURN", "HIRAISHIN")])])
C("UZ29", "仙法·熔遁螺旋手里剑", "UZUMAKI", 4, "NINJUTSU", "FIRE", ["BIJUU", "PIERCE"],
  [dmg(45, ignore=True), st("BURN", 8), st("VULNERABLE", 1, 2)])
C("UZ30", "仙法·磁遁螺旋丸", "UZUMAKI", 3, "NINJUTSU", "EARTH", ["BIJUU", "SEAL"],
  [dmg(28), st("SEAL", 1, 2), st("ROOT", 1, 2)])
C("UZ31", "漩涡生命体魄", "UZUMAKI", 1, "FORM", "YANG", ["BLOODLINE"], [max_hp(15)])
C("UZ32", "金刚封锁", "UZUMAKI", 2, "NINJUTSU", "YANG", ["BLOODLINE", "SEAL"],
  [dmg(14), dispel(), st("SEAL", 2, 2)])
C("UZ33", "金刚封锁·千链牢笼", "UZUMAKI", 3, "NINJUTSU", "YANG", ["BLOODLINE", "CONTROL"],
  [dmg(22), st("ROOT", 1, 2), st("SEAL", 1, 2)])
C("UZ34", "八卦封印", "UZUMAKI", 2, "NINJUTSU", "YANG", ["SEAL"],
  [st("WEAKEN", 1, 2), remove("LOST_SANITY")])
C("UZ35", "四象封印", "UZUMAKI", 1, "NINJUTSU", "YANG", ["SEAL"], [block(14), discard(1, True)])
C("UZ36", "五行解印", "UZUMAKI", 1, "NINJUTSU", "NONE", ["PURGE"],
  [remove("SEAL"), remove("CHAKRA_LOCK"), remove_negative(), draw(2)])
C("UZ37", "封印术·缚", "UZUMAKI", 1, "NINJUTSU", "NONE", ["CONTROL"], [st("SEAL", 1, 1), st("WEAKEN", 1, 1)])
C("UZ38", "神乐心眼(香燐)", "UZUMAKI", 1, "FORM", "NONE", ["SENSE"],
  [promote("ACCURACY", 1, 3, 35), promote("CRIT_CHANCE", 1, 3, 35)])
C("UZ39", "治愈咬(香燐)", "UZUMAKI", 2, "NINJUTSU", "YANG", ["HEAL"], [heal(30)])
C("UZ40", "漩涡查克拉供给", "UZUMAKI", 0, "NINJUTSU", "YANG", ["RESOURCE"],
  [self_damage(8), chakra(3), promote("SUMMON_EXTRA_ACTION", 1, 1, 1)])

# ---------------------------------------------------------------------------
# B. UZUMAKI 41-80
# ---------------------------------------------------------------------------
C("UZ41", "阴封印·百豪(水户秘传)", "UZUMAKI", 2, "FORM", "YANG", ["HEAL"],
  [promote("HEAL_PER_TURN", 1, 4, 12), promote("TAIJUTSU_FLAT", 1, 4, 5)])
C("UZ42", "死神面具(漩涡纳面堂)", "UZUMAKI", 1, "TOOL", "YIN", ["EXHAUST"],
  [self_damage(15), draw(3)], exhaust=True)
C("UZ43", "尸鬼封尽", "UZUMAKI", 2, "NINJUTSU", "YIN", ["ULTIMATE_SEAL"],
  [dmg(0, per=2, scale="MISSING_HP", true=True), st("SEAL", 1, 2), set_hp(1)])
C("UZ44", "里四象封印", "UZUMAKI", 3, "NINJUTSU", "YIN", ["DESPERATE"],
  [promote("REFLECT_PERCENT", 1, 1, 100)])
C("UZ45", "生命共鸣护盾", "UZUMAKI", 2, "NINJUTSU", "YANG", ["DEFENSE"],
  [block_pct(20), promote("BLOCK_RETENTION", 1, 2, 50)])
C("UZ46", "压制查克拉·汲取(长门)", "UZUMAKI", 2, "NINJUTSU", "NONE", ["ABSORB"],
  [st("WEAKEN", 1, 1), chakra(2), heal(12)])
C("UZ47", "封术吸印(饿鬼道衍)", "UZUMAKI", 1, "NINJUTSU", "NONE", ["ABSORB"],
  [promote("ABSORB_NINJUTSU", 1, 1, 25)])
C("UZ48", "外道·查克拉龙", "UZUMAKI", 4, "NINJUTSU", "YIN", ["FORBIDDEN"],
  [lose_hp(20), dmg(50, ignore=True), dispel()])
C("UZ49", "特制苦无·飞雷神术式", "UZUMAKI", 1, "TOOL", "NONE", ["HIRAISHIN"],
  [dmg(6), st("HIRAISHIN_MARK", 2), draw(1)])
C("UZ50", "飞雷神苦无齐射", "UZUMAKI", 2, "TOOL", "NONE", ["HIRAISHIN"],
  [dmg(4, hits=3), st("HIRAISHIN_MARK", 3), add_card("B01", 0, True)])
C("UZ51", "飞雷神之术", "UZUMAKI", 1, "NINJUTSU", "SPACE_TIME", ["HIRAISHIN"],
  [promote("DODGE", 1, 1, 60), promote("SPEED", 1, 1, 25)],
  cost_rules=[cost_rule("TARGET_HAS_STATUS", "HIRAISHIN_MARK", 1, override=0)])
C("UZ52", "飞雷神二段", "UZUMAKI", 2, "NINJUTSU", "SPACE_TIME", ["HIRAISHIN", "BURST", "IGNORE_BLOCK"],
  [consume_status("HIRAISHIN_MARK", 1), dmg(26, ignore=True, guaranteed=True)],
  upgrade={"name": "飞雷神二段+",
           "effects": [consume_status("HIRAISHIN_MARK", 1), dmg(36, ignore=True, guaranteed=True)]})
C("UZ53", "飞雷神·互瞬回旋之术", "UZUMAKI", 2, "NINJUTSU", "SPACE_TIME", ["HIRAISHIN", "COUNTER"],
  [consume_status("HIRAISHIN_MARK", 1), promote("REFLECT_ATTACK", 1, 1, 100)])
C("UZ54", "时空间结界·导雷", "UZUMAKI", 2, "NINJUTSU", "SPACE_TIME", ["HIRAISHIN", "DEFENSE"],
  [block(12), promote("ABSORB_RANGED_ULT", 1, 1, 1)])
C("UZ55", "飞雷神·时空连斩", "UZUMAKI", 2, "TAIJUTSU", "SPACE_TIME", ["HIRAISHIN", "MULTI_HIT"],
  [dmg(0, per=10, scale="TARGET_STATUS", key="HIRAISHIN_MARK")])
C("UZ56", "螺旋闪光超轮舞吼三式", "UZUMAKI", 3, "NINJUTSU", "SPACE_TIME", ["HIRAISHIN", "FINISHER"],
  [dmg(0, per=27, scale="TARGET_STATUS", key="HIRAISHIN_MARK", consume=True, ignore=True,
       guaranteed=True)],
  **requirements(cond("TARGET_STATUS_AT_LEAST", "HIRAISHIN_MARK", 2)))
C("UZ57", "术式扩散", "UZUMAKI", 0, "NINJUTSU", "SPACE_TIME", ["HIRAISHIN"],
  [st("HIRAISHIN_MARK", 1), promote("NINJUTSU_FLAT", 1, 1, 3)])
C("UZ58", "时空瞬身截击", "UZUMAKI", 1, "TAIJUTSU", "SPACE_TIME", ["HIRAISHIN"],
  [consume_status("HIRAISHIN_MARK", 1), remove("CHARGE", "ENEMY"), dmg(15)], **requirements(cond("TARGET_HAS_STATUS", "CHARGE")))
C("UZ59", "苦无回收", "UZUMAKI", 0, "TOOL", "SPACE_TIME", ["HIRAISHIN", "DRAW"],
  [return_from_discard("HIRAISHIN", True)])
C("UZ60", "时空残影", "UZUMAKI", 1, "NINJUTSU", "SPACE_TIME", ["HIRAISHIN", "CLONE"],
  [consume_status("HIRAISHIN_MARK", 1), clone(2), block(10)])
C("UZ61", "黄金闪光", "UZUMAKI", 3, "FORM", "SPACE_TIME", ["HIRAISHIN", "FORM"],
  [promote("HIRAISHIN_FREE", 1, 0, 1), promote("SPEED", 1, 0, 20)])
C("UZ62", "飞雷神·绝对回避", "UZUMAKI", 1, "NINJUTSU", "SPACE_TIME", ["HIRAISHIN", "EXHAUST"],
  [promote("DODGE", 1, 1, 100), flag("NEXT_CHAKRA", 1)], exhaust=True)
C("UZ63", "凝聚自然能量", "UZUMAKI", 1, "NINJUTSU", "NATURE", ["SAGE"], [block(8), nature(40)])
C("UZ64", "仙法·静心感应", "UZUMAKI", 0, "NINJUTSU", "NATURE", ["SAGE"], [nature(25), draw(1)])
C("UZ65", "仙人模式", "UZUMAKI", 2, "FORM", "NATURE", ["SAGE"],
  [promote("SAGE_MODE", 1, 0, 0), promote("ALL_DAMAGE_FLAT", 1, 0, 8)],
  **requirements(cond("NATURE_AT_LEAST", minimum=50), cond("CLONES_AT_LEAST", minimum=2), any_of=True))
C("UZ66", "仙法·蛙组手", "UZUMAKI", 1, "TAIJUTSU", "NATURE", ["SAGE"],
  [dmg(14, ignore=True), st("STUN", 1, 1)])
C("UZ67", "仙法·蛙鸣", "UZUMAKI", 2, "GENJUTSU", "NATURE", ["SAGE", "CONTROL"],
  [dmg(15, true=True), st("GENJUTSU_CONFUSE", 1, 2)], **requirements(cond("SAGE_MODE")))
C("UZ68", "仙法·超大玉螺旋多连丸", "UZUMAKI", 4, "NINJUTSU", "NATURE", ["SAGE", "MULTI_HIT"],
  [dmg(14, hits=3), dmg(14, hits=2, conds=[cond("SELF_HAS_STATUS", "SAGE_MODE")])])
C("UZ69", "仙法·五右卫门", "UZUMAKI", 3, "NINJUTSU", "FIRE", ["SAGE", "MIXED"],
  [dmg(32), st("BURN", 8)],
  **requirements(cond("SAGE_MODE"), cond("SUMMON_ACTIVE_TAG", "TOAD"), any_of=True))
C("UZ70", "九尾查克拉泄露", "UZUMAKI", 0, "NINJUTSU", "BIJUU", ["BIJUU", "RESOURCE"],
  [self_damage(6), chakra(2), bijuu(30), draw(2)])
C("UZ71", "妖狐之衣·三尾", "UZUMAKI", 2, "FORM", "BIJUU", ["BIJUU"],
  [promote("ALL_DAMAGE_FLAT", 1, 0, 6), promote("BLOCK_PER_TURN", 1, 0, 10),
   promote("BIJUU_CORROSION", 1, 0, 3)])
C("UZ72", "尾兽暴走·四尾", "UZUMAKI", 2, "FORM", "BIJUU", ["BIJUU", "RAGE"],
  [promote("ALL_DAMAGE_FLAT", 1, 0, 12), promote("CHAKRA_PER_TURN", 1, 0, 1),
   add_curse("TOKEN_WANTED", 2)])
C("UZ73", "妖狐之手·抓取", "UZUMAKI", 1, "TAIJUTSU", "BIJUU", ["BIJUU"],
  [dmg(12), st("ROOT", 1, 1)])
C("UZ74", "尾兽咆哮", "UZUMAKI", 2, "NINJUTSU", "BIJUU", ["BIJUU", "SUPPRESS"],
  [dmg(18), lose_block(20), st("WEAKEN", 2, 2)])
C("UZ75", "尾兽玉", "UZUMAKI", 4, "NINJUTSU", "BIJUU", ["BIJUU", "FINISHER"],
  [dmg(65), lose_block(999)],
  **requirements(cond("BIJUU_AT_LEAST", minimum=60), cond("KCM_MODE"), any_of=True))
C("UZ76", "九尾查克拉模式 (KCM)", "UZUMAKI", 3, "FORM", "YANG", ["BIJUU", "FORM"],
  [remove_negative(), promote("KCM", 1, 0, 0), promote("CHAKRA_PER_TURN", 1, 0, 2),
   promote("SPEED", 1, 0, 20), promote("DODGE", 1, 0, 20)])
C("UZ77", "九喇嘛连接·尾兽化", "UZUMAKI", 4, "FORM", "BIJUU", ["BIJUU", "ULTIMATE"],
  [promote("BLOCK_PER_TURN", 1, 0, 25), promote("ALL_DAMAGE_FLAT", 1, 0, 15)],
  **requirements(cond("KCM")))
C("UZ78", "九尾分身·自然汲取", "UZUMAKI", 2, "NINJUTSU", "NATURE", ["SAGE", "BIJUU"],
  [clone(1), promote("NATURE_PER_TURN", 1, 0, 50), promote("CHAKRA_PER_TURN", 1, 0, 1)])
C("UZ79", "六道仙人模式", "UZUMAKI", 4, "FORM", "SIX_PATHS", ["ULTIMATE"],
  [promote("SIX_PATHS", 1, 0, 0), promote("ALL_DAMAGE_FLAT", 1, 0, 20),
   promote("CONTROL_IMMUNITY", 1, 0, 1)],
  **requirements(cond("SAGE_MODE"), cond("KCM_MODE"), any_of=True))
C("UZ80", "六道·超大玉螺旋手里剑", "UZUMAKI", 5, "NINJUTSU", "SIX_PATHS", ["ULTIMATE", "EXHAUST"],
  [dmg(110, true=True, ignore=True), dispel()], exhaust=True,
  **requirements(cond("SIX_PATHS")))

# ---------------------------------------------------------------------------
# C. UCHIHA 1-40
# ---------------------------------------------------------------------------
C("UC01", "火遁·豪火球之术", "UCHIHA", 1, "NINJUTSU", "FIRE", ["BURN"], [dmg(8), st("BURN", 4)])
C("UC02", "火遁·凤仙火之术", "UCHIHA", 1, "NINJUTSU", "FIRE", ["MULTI_HIT"],
  [dmg(3, hits=4), st("BURN", 4)])
C("UC03", "火遁·凤仙花爪红", "UCHIHA", 2, "NINJUTSU", "FIRE", ["TOOL", "MULTI_HIT"],
  [dmg(5, hits=4), st("BURN", 4)])
C("UC04", "火遁·龙火之术", "UCHIHA", 1, "NINJUTSU", "FIRE", ["COMBO"],
  [dmg(10), dmg(10, conds=[cond("TARGET_STUNNED_OR_ROOTED")]), st("BURN", 4, conds=[cond("TARGET_STUNNED_OR_ROOTED")])])
C("UC05", "火遁·豪龙火之术", "UCHIHA", 2, "NINJUTSU", "FIRE", ["WEATHER"],
  [dmg(18), st("BURN", 6), promote("RAIN_CLOUD", 1, 3)])
C("UC06", "火遁·豪火灭却(斑)", "UCHIHA", 3, "NINJUTSU", "FIRE", ["AOE"],
  [dmg(24, guaranteed=True), st("BURN", 10)])
C("UC07", "火遁·豪火灭失", "UCHIHA", 2, "NINJUTSU", "FIRE", ["PIERCE"], [dmg(20, ignore=True), st("BURN", 5)])
C("UC08", "火遁·爆风乱舞(带土)", "UCHIHA", 3, "NINJUTSU", "FIRE", ["KAMUI", "COMBO"],
  [dmg(22), st("BURN", 6), dmg(10, conds=[cond("SELF_HAS_STATUS", "INTANGIBLE")])],
  cost_rules=[cost_rule("SELF_HAS_STATUS", "INTANGIBLE", 1, delta=-1)])
C("UC09", "宇智波流·操手里剑之术", "UCHIHA", 1, "TOOL", "NONE", ["RANGED"],
  [dmg(4, hits=3), dmg(2, hits=3, conds=[cond("TARGET_STATUS_AT_LEAST", "BURN", 1)])])
C("UC10", "钢丝牵引·死角折射", "UCHIHA", 1, "TOOL", "NONE", ["ANTI_DODGE"],
  [dmg(7, guaranteed=True), st("ROOT", 1, 1)])
C("UC11", "宇智波流·日晕舞", "UCHIHA", 2, "TAIJUTSU", "FIRE", ["SWORD"],
  [dmg(16), st("BURN", 4), draw(1, [cond("HAND_HAS_TAG", "FIRE")])])
C("UC12", "宇智波反弹(焰团扇)", "UCHIHA", 2, "TOOL", "WIND", ["COUNTER"],
  [block(15), promote("REFLECT_ATTACK", 1, 1, 100)])
C("UC13", "焰团扇·风遁阵", "UCHIHA", 1, "TOOL", "WIND", ["BREAK"],
  [dmg(10), dispel(), st("BURN", 3)])
C("UC14", "火焰之刃·燃尽", "UCHIHA", 1, "TAIJUTSU", "FIRE", ["BURST"],
  [dmg(0, per=4, scale="TARGET_STATUS", key="BURN", consume=True, multiplier=0.5)])
C("UC15", "灼烧蔓延", "UCHIHA", 0, "NINJUTSU", "FIRE", ["SUPPORT"], [amplify("BURN", 50)])
C("UC16", "宇智波的傲慢", "UCHIHA", 0, "FORM", "NONE", ["BLOODLINE"],
  [promote("CHAKRA_PER_TURN", 1, 0, 1, conds=[cond("SELF_HP_BELOW_PERCENT", minimum=50)])])
C("UC17", "写轮眼·一勾玉", "UCHIHA", 1, "FORM", "YIN", ["DOUJUTSU"],
  [promote("SHARINGAN", 1, 0), promote("DODGE", 1, 0, 25)])
C("UC18", "写轮眼·二勾玉", "UCHIHA", 2, "FORM", "YIN", ["DOUJUTSU"],
  [promote("SHARINGAN", 1, 0), promote("DODGE", 1, 0, 35), promote("TAIJUTSU_FLAT", 1, 0, 3),
   promote("DODGE_COUNTER", 1, 0, 5)])
C("UC19", "写轮眼·三勾玉", "UCHIHA", 2, "FORM", "YIN", ["DOUJUTSU"],
  [promote("SHARINGAN", 1, 0), promote("DODGE", 1, 0, 45),
   promote("DAMAGE_TAKEN_MULT", 1, 0, -20)])
C("UC20", "写轮眼·动态视力", "UCHIHA", 1, "NINJUTSU", "YIN", ["DODGE"], [promote("DODGE", 1, 1, 80)])
C("UC21", "写轮眼·忍术拷贝", "UCHIHA", 1, "NINJUTSU", "YIN", ["COPY"], [copy_last_enemy_skill()],
  **requirements(cond("SELF_HAS_STATUS", "SHARINGAN")))
C("UC22", "宇智波剑术·瞬斩", "UCHIHA", 1, "TAIJUTSU", "NONE", ["SWORD"],
  [dmg(9), dmg(6, conds=[cond("DODGED_THIS_TURN")])])
C("UC23", "草薙剑·绝断", "UCHIHA", 2, "TAIJUTSU", "LIGHTNING", ["SWORD", "PIERCE"],
  [dmg(18, ignore=True), st("BLEED", 2)])
C("UC24", "狮子连弹", "UCHIHA", 2, "TAIJUTSU", "NONE", ["CRIT"],
  [dmg(16), dmg(8, conds=[cond("ENEMY_ATTACKED_LAST_TURN")])])
C("UC25", "瞬身止水·残像斩", "UCHIHA", 2, "TAIJUTSU", "NONE", ["MOBILITY", "MULTI_HIT"],
  [dmg(7, hits=3), promote("SPEED", 1, 1, 15), block(8)])
C("UC26", "乌鸦分身术(鼬)", "UCHIHA", 1, "GENJUTSU", "YIN", ["DODGE"],
  [promote("DODGE", 1, 1, 100), st("BLIND", 1, 1)])
C("UC27", "泡沫(指尖幻术)", "UCHIHA", 1, "GENJUTSU", "YIN", ["CONTROL"],
  [dmg(8, true=True), st("ACCURACY", 1, 1, -50)])
C("UC28", "魔幻·枷杭之术", "UCHIHA", 2, "GENJUTSU", "YIN", ["HARD_CONTROL", "EXHAUST"],
  [dmg(12, true=True), st("STUN", 1, 1)], exhaust=True)
C("UC29", "魔幻·镜天地转", "UCHIHA", 1, "GENJUTSU", "YIN", ["COUNTER"],
  [promote("REFLECT_GENJUTSU", 1, 1, 100)])
C("UC30", "魔幻·奈烙见之术", "UCHIHA", 1, "GENJUTSU", "YIN", ["WEAKEN"], [st("FEAR", 1, 2)])
C("UC31", "雷遁·千鸟", "UCHIHA", 2, "NINJUTSU", "LIGHTNING", ["PIERCE"],
  [dmg(22, ignore=True), st("PARALYZE", 1, 1)])
C("UC32", "千鸟锐枪", "UCHIHA", 1, "NINJUTSU", "LIGHTNING", ["RANGED"],
  [dmg(14, ignore=True)], cost_rules=[cost_rule("TARGET_HAS_STATUS", "PARALYZE", 1, override=0)])
C("UC33", "千鸟流", "UCHIHA", 2, "NINJUTSU", "LIGHTNING", ["COUNTER"],
  [dmg(14), st("PARALYZE", 2, 2), promote("COUNTER_DAMAGE", 1, 1, 10)])
C("UC34", "千鸟刃", "UCHIHA", 1, "NINJUTSU", "LIGHTNING", ["ENCHANT"],
  [dmg(8), promote("LIGHTNING_ENCHANT", 1, 1, 5)])
C("UC35", "千鸟千本", "UCHIHA", 1, "NINJUTSU", "LIGHTNING", ["MULTI_HIT"], [dmg(3, hits=5, ignore=True)])
C("UC36", "雷遁·伪暗", "UCHIHA", 2, "NINJUTSU", "LIGHTNING", ["PIERCE"],
  [dmg(20, ignore=True), dispel()])
C("UC37", "雷雨云召唤", "UCHIHA", 1, "NINJUTSU", "WATER", ["WEATHER"],
  [promote("RAIN_CLOUD", 1, 3), promote("LIGHTNING_BOOST", 1, 3, 30)])
C("UC38", "雷遁·麒麟", "UCHIHA", 4, "NINJUTSU", "LIGHTNING", ["FINISHER", "WEATHER"],
  [dmg(55), st("PARALYZE", 1, 1)],
  cost_rules=[cost_rule("SELF_HAS_STATUS", "RAIN_CLOUD", 1, override=0),
              cost_rule("TARGET_STATUS_AT_LEAST", "BURN", 8, override=0)])
C("UC39", "天之咒印·状态一", "UCHIHA", 1, "FORM", "YIN", ["CURSE"],
  [promote("ALL_DAMAGE_FLAT", 1, 0, 4), promote("CHAKRA_PER_TURN", 1, 0, 1)])
C("UC40", "咒印状态二", "UCHIHA", 2, "FORM", "YIN", ["CURSE"],
  [promote("ALL_DAMAGE_FLAT", 1, 0, 9), promote("DODGE", 1, 0, 30),
   promote("SELF_DAMAGE_PER_TURN", 1, 0, 4)])
C("UC41", "黑色千鸟(羽击千鸟)", "UCHIHA", 3, "NINJUTSU", "LIGHTNING", ["CURSE", "BURST"],
  [dmg(36, ignore=True), remove("CHARGE", "ENEMY")], **requirements(cond("SELF_HAS_STATUS", "CURSE")))
C("UC42", "大蛇流·替身术", "UCHIHA", 2, "NINJUTSU", "NONE", ["HEAL", "EXHAUST"],
  [remove_negative(), heal(20), draw(1)], exhaust=True)
C("UC43", "潜影多蛇手", "UCHIHA", 1, "NINJUTSU", "NONE", ["POISON"],
  [dmg(7), st("POISON", 4), st("ROOT", 1, 1)])
C("UC44", "咒印解放·暴虐", "UCHIHA", 0, "NINJUTSU", "YIN", ["CURSE", "RESOURCE"],
  [self_damage(8), chakra(2), promote("NINJUTSU_FLAT", 1, 1, 6)])

# ---------------------------------------------------------------------------
# C. UCHIHA 41-80
# ---------------------------------------------------------------------------
C("UC45", "万花筒写轮眼", "UCHIHA", 2, "FORM", "YIN", ["DOUJUTSU"],
  [promote("MANGEKYO", 1, 0, 0), promote("SHARINGAN", 1, 0)])
C("UC46", "瞳术·天照", "UCHIHA", 2, "NINJUTSU", "FIRE", ["DOUJUTSU", "AMATERASU"],
  [dmg(10), st("AMATERASU", 8), blind(2, "SELF")])
C("UC47", "炎遁·加具土命", "UCHIHA", 1, "NINJUTSU", "FIRE", ["DOUJUTSU", "AMATERASU"],
  [dmg(0, per=4, scale="TARGET_STATUS", key="AMATERASU",
       conds=[cond("TARGET_HAS_STATUS", "AMATERASU")]),
   st("AMATERASU", 4, conds=[cond("TARGET_HAS_STATUS", "AMATERASU", negate=True)]),
   blind(1, "SELF")])
C("UC48", "炎遁·黑炎荆棘盾", "UCHIHA", 2, "NINJUTSU", "FIRE", ["DOUJUTSU", "DEFENSE"],
  [block(18), promote("THORNS_BURN", 1, 1, 5), blind(1, "SELF")])
C("UC49", "炎遁·八坂之勾玉黑炎", "UCHIHA", 3, "NINJUTSU", "FIRE", ["DOUJUTSU", "BURST"],
  [dmg(24), st("AMATERASU", 6), detonate("AMATERASU", per=1), blind(2, "SELF")])
C("UC50", "瞳术·月读", "UCHIHA", 3, "GENJUTSU", "YIN", ["DOUJUTSU", "HARD_CONTROL"],
  [dmg(32, true=True), st("STUN", 1, 2), blind(3, "SELF")], **requirements(cond("MANGEKYO")))
C("UC51", "瞳术·神威(虚化/带土)", "UCHIHA", 1, "NINJUTSU", "SPACE_TIME", ["DOUJUTSU", "INVINCIBLE"],
  [promote("INTANGIBLE", 1, 1), blind(1, "SELF")])
C("UC52", "瞳术·神威(空间扭曲)", "UCHIHA", 3, "NINJUTSU", "SPACE_TIME", ["DOUJUTSU", "PIERCE"],
  [dmg(36, true=True, ignore=True), dispel(), blind(2, "SELF")], **requirements(cond("MANGEKYO")))
C("UC53", "神威·手里剑", "UCHIHA", 2, "TOOL", "SPACE_TIME", ["DOUJUTSU", "CLEAR"],
  [dmg(15), remove_clones(0), blind(1, "SELF")])
C("UC54", "双神威·神威雷切", "UCHIHA", 4, "NINJUTSU", "LIGHTNING", ["DOUJUTSU", "ULTIMATE"],
  [dmg(55, true=True, ignore=True), blind(3, "SELF")],
  **requirements(cond("MANGEKYO"), cond("LOST_EYES_LESS_THAN", minimum=1)))
C("UC55", "瞳术·别天神(止水)", "UCHIHA", 3, "GENJUTSU", "YIN", ["DOUJUTSU", "ULTIMATE", "EXHAUST"],
  [st("STUN", 1, 2), st("GENJUTSU_CONFUSE", 1, 2), blind(4, "SELF")], exhaust=True,
  **requirements(cond("MANGEKYO")))
C("UC56", "乌鸦守护·别天神自动触发", "UCHIHA", 2, "GENJUTSU", "YIN", ["DOUJUTSU", "COUNTER"],
  [promote("REFLECT_GENJUTSU", 1, 2), chakra(3)])
C("UC57", "禁术·伊邪那岐", "UCHIHA", 2, "NINJUTSU", "YIN", ["FORBIDDEN", "REVIVE"],
  [izanagi(3), lose_eye()], exhaust=True,
  **requirements(cond("LOST_EYES_LESS_THAN", minimum=2)))
C("UC58", "禁术·伊邪那美", "UCHIHA", 3, "GENJUTSU", "YIN", ["FORBIDDEN", "LOOP"],
  [st_force("IZANAMI", 1, 2), st_force("STUN", 1, 2), lose_eye()], exhaust=True,
  **requirements(cond("MANGEKYO"), cond("LOST_EYES_LESS_THAN", minimum=2)))
C("UC59", "永恒万花筒写轮眼", "UCHIHA", 3, "FORM", "YIN", ["DOUJUTSU", "ULTIMATE"],
  [eternal(), clear_lost_eyes()])
C("UC60", "瞳力爆发·视界过载", "UCHIHA", 0, "NINJUTSU", "YIN", ["DOUJUTSU", "RESOURCE"],
  [blind(3, "SELF"), draw(3), chakra(2)])
C("UC61", "双眼共鸣·瞬发", "UCHIHA", 1, "NINJUTSU", "YIN", ["DOUJUTSU"],
  [promote("DOUBLE_NEXT_DOUJUTSU", 1, 1, 1)],
  **requirements(cond("LOST_EYES_LESS_THAN", minimum=1)))
C("UC62", "血色宿命(越战越强)", "UCHIHA", 1, "FORM", "YIN", ["BLOODLINE"],
  [promote("NINJUTSU_FLAT", 1, 0, 3)])
C("UC63", "须佐能乎·肋骨", "UCHIHA", 2, "NINJUTSU", "YIN", ["SUSANOO", "DEFENSE"],
  [block(24), promote("COUNTER_DAMAGE", 1, 1, 10), blind(1, "SELF")])
C("UC64", "须佐能乎·骷髅巨拳", "UCHIHA", 2, "TAIJUTSU", "YIN", ["SUSANOO"],
  [dmg(26), lose_block(999), st("WEAKEN", 1, 1), blind(1, "SELF")])
C("UC65", "须佐能乎·半身形态", "UCHIHA", 3, "FORM", "YIN", ["SUSANOO", "FORM"],
  [promote("SUSANOO", 1, 0), promote("BLOCK_PER_TURN", 1, 0, 15),
   promote("ALL_DAMAGE_FLAT", 1, 0, 8), blind(2, "SELF")])
C("UC66", "须佐能乎·八坂之勾玉", "UCHIHA", 3, "NINJUTSU", "YIN", ["SUSANOO", "MULTI_HIT"],
  [dmg(12, hits=3)], **requirements(cond("SUSANOO")))
C("UC67", "须佐神器·十拳剑(鼬)", "UCHIHA", 3, "TAIJUTSU", "YIN", ["SUSANOO", "ARTIFACT"],
  [dmg(30), dmg(30, true=True, conds=[cond("TARGET_HP_BELOW_PERCENT", minimum=20)]),
   blind(2, "SELF")], **requirements(cond("SUSANOO")))
C("UC68", "须佐神器·八咫镜(鼬)", "UCHIHA", 2, "NINJUTSU", "YANG", ["SUSANOO", "ARTIFACT"],
  [block(30), promote("ALL_ELEMENT_SHIELD", 1, 1), blind(2, "SELF")], **requirements(cond("SUSANOO")))
C("UC69", "须佐能乎·乌天狗铠甲", "UCHIHA", 3, "FORM", "YIN", ["SUSANOO", "UPGRADE"],
  [promote("BLOCK_PER_TURN", 1, 0, 22), promote("ALL_DAMAGE_FLAT", 1, 0, 12),
   promote("DODGE", 1, 0, 20)])
C("UC70", "完全体·须佐能乎", "UCHIHA", 4, "FORM", "YIN", ["SUSANOO", "ULTIMATE"],
  [promote("FULL_SUSANOO", 1, 0), promote("BLOCK_PER_TURN", 1, 0, 35),
   promote("ALL_DAMAGE_FLAT", 1, 0, 18)], **requirements(cond("ETERNAL_MANGEKYO")))
C("UC71", "须佐能乎·劈山一击", "UCHIHA", 2, "TAIJUTSU", "YIN", ["SUSANOO"],
  [dmg(45, guaranteed=True), lose_block(999)], **requirements(cond("FULL_SUSANOO")))
C("UC72", "威装·须佐能乎", "UCHIHA", 4, "FORM", "YIN", ["SUSANOO", "ULTIMATE"],
  [promote("CRIT_CHANCE", 1, 0, 50), block(15)])
C("UC73", "轮回眼觉醒", "UCHIHA", 3, "FORM", "SIX_PATHS", ["RINNEGAN"],
  [promote("RINNEGAN", 1, 0), max_chakra(1), promote("DRAW_PER_TURN", 1, 0, 1), clear_lost_eyes()])
C("UC74", "轮回眼·天手力", "UCHIHA", 1, "NINJUTSU", "SPACE_TIME", ["RINNEGAN", "COUNTER"],
  [promote("REFLECT_PERCENT", 1, 1, 50), promote("DODGE", 1, 1, 100)])
C("UC75", "万象天引", "UCHIHA", 1, "NINJUTSU", "GRAVITY", ["RINNEGAN"],
  [dmg(10), remove("DODGE", "ENEMY"), remove("STEALTH", "ENEMY"), st("VULNERABLE", 1, 1)])
C("UC76", "神罗天征", "UCHIHA", 2, "NINJUTSU", "REPULSION", ["RINNEGAN"],
  [dmg(20), block(18), remove_clones(0)])
C("UC77", "地爆天星", "UCHIHA", 4, "NINJUTSU", "GRAVITY", ["RINNEGAN", "CONTROL"],
  [dmg(40), st("SEAL", 1, 1), st("STUN", 1, 1)])
C("UC78", "轮墓·边狱(斑)", "UCHIHA", 3, "NINJUTSU", "SIX_PATHS", ["RINNEGAN", "CLONE"],
  [promote("RINNEGAN_SHADOW", 2, 3, 15)])
C("UC79", "天碍震星(斑)", "UCHIHA", 4, "NINJUTSU", "EARTH", ["SUSANOO", "RINNEGAN"],
  [dmg(35), promote("METEOR", 1, 2, 45, "ENEMY")])
C("UC80", "因陀罗之矢 / 六道雷枪", "UCHIHA", 5, "NINJUTSU", "LIGHTNING", ["ULTIMATE", "EXHAUST"],
  [dmg(115, true=True, ignore=True), dispel(), lose_block(999)], exhaust=True,
  **requirements(cond("FULL_SUSANOO"), cond("RINNEGAN"), any_of=True))

# ---------------------------------------------------------------------------
# D. SUMMONS (16)
# ---------------------------------------------------------------------------
S("SM01", "忍犬·帕克小队", 1, ["DOG"], 3,
  on_summon=[remove("STEALTH", "ENEMY")], on_turn_end=[dmg(4), st("ROOT", 1, 1)])
S("SM02", "忍龟(凯的通灵)", 1, ["TURTLE"], 3,
  on_summon=[block(10)], on_turn_end=[block(6)])
S("SM03", "猿猴王·猿魔", 2, ["MONKEY"], 3,
  on_summon=[promote("TAIJUTSU_FLAT", 1, 3, 6)], on_turn_end=[dmg(10), lose_block(5)])
S("SM04", "镰鼬·镰多利", 2, ["WEASEL"], 3,
  on_summon=[dispel()], on_turn_end=[dmg(8, hits=1), lose_block(5)])
S("SM05", "梦貘(团藏)", 2, ["Baku".upper()], 3,
  on_summon=[promote("NINJUTSU_FLAT", 1, 3, 5)], on_turn_end=[lose_block(8), st("VULNERABLE", 1, 1)])
S("SM06", "三重罗生门", 2, ["GATE"], 1, intercept=45)
S("SM07", "蛞蝓(纲手/小樱)", 3, ["SLUG"], 4,
  on_summon=[remove_negative(amount=2)], on_turn_end=[heal(10)])
S("SM08", "蛤蟆吉 & 蛤蟆龙", 1, ["TOAD"], 3, on_turn_end=[dmg(7)])
S("SM09", "蛤蟆健", 2, ["TOAD"], 3, on_summon=[block(12)], on_turn_end=[block(10)])
S("SM10", "蛤蟆文太", 3, ["TOAD"], 4, on_summon=[dmg(18)], on_turn_end=[dmg(12)])
S("SM11", "深作与志麻(二大仙人)", 4, ["TOAD", "SAGE"], 4,
  on_summon=[promote("NATURE_PER_TURN", 1, 0, 40)], on_turn_end=[st("STUN", 1, 1)])
S("SM12", "九喇嘛(实体化尾兽)", 4, ["BIJUU", "KCM"], 4,
  on_turn_end=[dmg(22), chakra(1)], **requirements(cond("KCM")))
S("SM13", "青蛇(佐助)", 2, ["SNAKE"], 3,
  on_summon=[promote("DODGE", 1, 0, 15)], on_turn_end=[dmg(8), st("POISON", 2)])
S("SM14", "万蛇(高傲祭品)", 3, ["SNAKE"], 3,
  on_summon=[dmg(24)], on_turn_end=[dmg(18), self_damage(4)])
S("SM15", "忍鹰·加尔达", 2, ["HAWK"], 3,
  on_summon=[promote("DODGE", 1, 0, 20)], on_turn_end=[draw(1)])
S("SM16", "止水的乌鸦群", 2, ["CROW"], 3,
  on_summon=[clear_blind()], on_turn_end=[st("ACCURACY", 1, 1, -20)])

# ---------------------------------------------------------------------------
# E. SECRET SCROLLS (16)
# ---------------------------------------------------------------------------
SC("SC01", "秘卷·霸体", 4,
   [purge_control(), promote("CONTROL_IMMUNITY", 1, 1), promote("DAMAGE_TAKEN_MULT", 1, 1, -40)])
SC("SC02", "秘卷·散", 4, [dispel(include_block=True), dmg(6)])
SC("SC03", "秘卷·查克拉", 4, [chakra(2), draw(1)])
SC("SC04", "秘卷·风杀阵", 3, [dmg(8), st("SPEED", 1, 1, -12), st("VULNERABLE", 1, 1)])
SC("SC05", "秘卷·扦插之术", 4, [st("ROOT", 1, 1), st("VULNERABLE", 1, 1)])
SC("SC06", "秘卷·雷电击", 3, [dmg(10, ignore=True), st("PARALYZE", 2, 2)])
SC("SC07", "秘卷·冻雪", 3, [dmg(8), st("WEAKEN", 1, 1)])
SC("SC08", "秘卷·阴愈伤灭", 5, [heal_pct(20), remove("BLEED"), remove("BURN"), remove("POISON")])
SC("SC09", "秘卷·水冲波", 3, [block(12)])
SC("SC10", "秘卷·土流枪", 3, [dmg(12), lose_block(10)])
SC("SC11", "秘卷·烈炎弹", 3, [dmg(6), st("BURN", 5)])
SC("SC12", "秘卷·禁术·保命(限1次)", 99, [promote("CHEAT_DEATH", 1, 0)])
SC("SC13", "秘卷·复", 4, [copy_last()])
SC("SC14", "秘卷·解印", 3, [remove("SEAL"), remove("CHAKRA_LOCK"), remove("CONFUSE"),
                             remove("GENJUTSU_CONFUSE"), chakra(1)])
SC("SC15", "秘卷·起爆阵", 3, [promote("TRAP_EXPLOSIVE", 2, 0, 8)])
SC("SC16", "秘卷·八卦回天", 4, [block(10), promote("REFLECT_PERCENT", 1, 1, 50)])

# ---------------------------------------------------------------------------
# Emit
# ---------------------------------------------------------------------------
ids = [card["id"] for card in cards]
if len(ids) != len(set(ids)):
    duplicates = sorted({card_id for card_id in ids if ids.count(card_id) > 1})
    raise SystemExit(f"duplicate card ids: {duplicates}")
if len(cards) != 232:
    raise SystemExit(f"expected 232 cards, built {len(cards)}")

OUT.parent.mkdir(parents=True, exist_ok=True)
OUT.write_text(json.dumps({"schema_version": 1, "cards": cards}, ensure_ascii=False, indent=2) + "\n",
               encoding="utf-8")
print(f"wrote {OUT} with {len(cards)} cards")

