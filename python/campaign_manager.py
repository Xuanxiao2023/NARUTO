"""Roguelike campaign layer for the Naruto battle engine.

The module has two layers:

* `CampaignManager` is pure Python and drives map generation, rewards, shops,
  events, relics and run progression. It talks to C++ only through
  `engine_bridge.EngineBridge` (JSON lines over stdin/stdout).
* `app` is an optional FastAPI surface for the Node.js CLI. FastAPI is imported
  lazily so the campaign core and its unittest suite work with the standard
  library alone.
"""

from __future__ import annotations

import json
import random
import uuid
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Callable, Iterable, Mapping

try:
    from engine_bridge import EngineBridge, EngineError
except ImportError:  # package-style import: python.campaign_manager
    from .engine_bridge import EngineBridge, EngineError

PROJECT_ROOT = Path(__file__).resolve().parents[1]
DATA_DIR = PROJECT_ROOT / "data"

NODE_LABELS = {
    "COMBAT": "遭遇战",
    "ELITE": "强敌突袭",
    "REST": "休息营地",
    "SHOP": "黑市 / 一乐拉面",
    "EVENT": "忍界奇遇",
    "BOSS": "章节宿命决战",
}

ROUTE_CLANS = {
    "UZUMAKI": {"BASE", "UZUMAKI"},
    "UCHIHA": {"BASE", "UCHIHA"},
    "CHAOS": {"BASE", "UZUMAKI", "UCHIHA"},
}


class CampaignError(RuntimeError):
    pass


@dataclass
class CardInstance:
    card_id: str
    upgraded: bool = False
    uid: str = field(default_factory=lambda: uuid.uuid4().hex[:10])

    def to_dict(self) -> dict[str, Any]:
        return {"uid": self.uid, "card_id": self.card_id, "upgraded": self.upgraded}


@dataclass
class MapNode:
    node_id: str
    layer: int
    act: int
    kind: str
    enemy_id: str = ""
    data: dict[str, Any] = field(default_factory=dict)

    def to_dict(self) -> dict[str, Any]:
        return {
            "id": self.node_id,
            "layer": self.layer,
            "act": self.act,
            "kind": self.kind,
            "label": NODE_LABELS.get(self.kind, self.kind),
            "enemy_id": self.enemy_id,
            "data": self.data,
        }


@dataclass
class RunState:
    run_id: str
    seed: int
    route: str
    difficulty: int
    chaos: bool
    act: int = 1
    layer: int = 0
    max_hp: int = 100
    hp: int = 100
    ryo: int = 100
    base_chakra: int = 3
    deck: list[CardInstance] = field(default_factory=list)
    relics: list[str] = field(default_factory=list)
    scrolls: list[str] = field(default_factory=list)
    lost_eyes: int = 0
    layers: list[list[MapNode]] = field(default_factory=list)
    active_node: MapNode | None = None
    pending: dict[str, Any] | None = None
    battle: Any = None
    game_over: bool = False
    victory: bool = False
    true_final_done: bool = False
    endless: bool = False
    endless_floor: int = 1
    train_used_acts: set[int] = field(default_factory=set)
    upgraded_ids: set[str] = field(default_factory=set)
    permanent_tag_damage: dict[str, int] = field(default_factory=dict)
    permanent_speed: int = 0
    retain_chakra_cap: int = 0
    form_cost_deltas: dict[str, int] = field(default_factory=dict)
    next_battle_mods: dict[str, Any] = field(default_factory=dict)
    flags: dict[str, Any] = field(default_factory=dict)
    log: list[str] = field(default_factory=list)

    def add_log(self, message: str) -> None:
        self.log.append(message)
        if len(self.log) > 500:
            self.log = self.log[-500:]

    def card_ids(self) -> list[str]:
        return [card.card_id for card in self.deck]

    def to_dict(self, include_battle: bool = False) -> dict[str, Any]:
        result = {
            "run_id": self.run_id,
            "seed": self.seed,
            "route": self.route,
            "difficulty": self.difficulty,
            "chaos": self.chaos,
            "act": self.act,
            "layer": self.layer,
            "max_hp": self.max_hp,
            "hp": self.hp,
            "ryo": self.ryo,
            "base_chakra": self.base_chakra,
            "deck": [card.to_dict() for card in self.deck],
            "relics": list(self.relics),
            "scrolls": list(self.scrolls),
            "lost_eyes": self.lost_eyes,
            "map": [[node.to_dict() for node in layer] for layer in self.layers],
            "current_nodes": [node.to_dict() for node in self.layers[self.layer]]
            if self.layer < len(self.layers)
            else [],
            "active_node": self.active_node.to_dict() if self.active_node else None,
            "pending": self.pending,
            "battle_active": self.battle is not None,
            "game_over": self.game_over,
            "victory": self.victory,
            "true_final_done": self.true_final_done,
            "endless": self.endless,
            "endless_floor": self.endless_floor,
            "permanent_tag_damage": dict(self.permanent_tag_damage),
            "permanent_speed": self.permanent_speed,
            "retain_chakra_cap": self.retain_chakra_cap,
            "form_cost_deltas": dict(self.form_cost_deltas),
            "next_battle_mods": dict(self.next_battle_mods),
            "upgraded_ids": sorted(self.upgraded_ids),
            "log": self.log[-40:],
        }
        if include_battle and self.battle is not None:
            result["battle"] = self.battle.state()
        return result


class GameData:
    def __init__(self, root: Path = DATA_DIR) -> None:
        self.root = root
        self.cards = self._load_list("cards.json", "cards")
        self.tokens = self._load_list("tokens.json", "cards")
        self.enemies = self._load_list("enemies.json", "enemies")
        self.relics = self._load_list("relics.json", "relics")
        self.events = self._load_list("events.json", "events")
        glossary_path = self.root / "glossary.json"
        with glossary_path.open(encoding="utf-8") as handle:
            self.glossary = json.load(handle)
        ui_keys_path = self.root / "ui_keys.json"
        with ui_keys_path.open(encoding="utf-8") as handle:
            self.ui_keys = json.load(handle)
        self.card_by_id = {card["id"]: card for card in self.cards + self.tokens}
        self.enemy_by_id = {enemy["id"]: enemy for enemy in self.enemies}
        self.relic_by_id = {relic["id"]: relic for relic in self.relics}
        self.event_by_id = {event["id"]: event for event in self.events}
        self.base_card_by_id = {card["id"]: card for card in self.cards}

    def _load_list(self, name: str, key: str) -> list[dict[str, Any]]:
        path = self.root / name
        with path.open(encoding="utf-8") as handle:
            raw = json.load(handle)
        value = raw.get(key)
        if not isinstance(value, list):
            raise CampaignError(f"{name} has no '{key}' array")
        return value

    def eligible_cards(
        self,
        route: str,
        act: int,
        chaos: bool = False,
        include_tier4: bool = True,
        exclude_tier3_plus: bool = False,
    ) -> list[dict[str, Any]]:
        allowed = ROUTE_CLANS["CHAOS" if chaos else route]
        cards: list[dict[str, Any]] = []
        for card in self.cards:
            if card.get("clan") not in allowed:
                continue
            if int(card.get("unlock_tier", 1)) > act:
                continue
            if exclude_tier3_plus and int(card.get("unlock_tier", 1)) >= 3:
                continue
            if not include_tier4 and int(card.get("unlock_tier", 1)) >= 4:
                continue
            cards.append(card)
        return cards

    def enemies_for(self, act: int, kind: str, route: str, chaos: bool = False) -> list[dict[str, Any]]:
        allowed_routes = {"ANY"}
        if route == "UZUMAKI":
            allowed_routes.add("UZUMAKI")
        elif route == "UCHIHA":
            allowed_routes.add("UCHIHA")
        elif chaos or route == "CHAOS":
            allowed_routes |= {"UZUMAKI", "UCHIHA"}
        result = [
            enemy
            for enemy in self.enemies
            if enemy["kind"] == kind
            and str(enemy.get("act")) == str(act)
            and enemy.get("route", "ANY") in allowed_routes
        ]
        if not result:
            result = [
                enemy
                for enemy in self.enemies
                if enemy["kind"] == kind and str(enemy.get("act")) == str(act)
            ]
        return result

    def relic_options(self, route: str, count: int, rng: random.Random, rarity: str | None = None) -> list[str]:
        allowed = {"ANY", route}
        pool = [
            relic["id"]
            for relic in self.relics
            if relic.get("route", "ANY") in allowed and (rarity is None or relic.get("rarity") == rarity)
        ]
        if not pool:
            pool = [relic["id"] for relic in self.relics]
        rng.shuffle(pool)
        return pool[:count]


class CampaignManager:
    def __init__(
        self,
        data: GameData | None = None,
        bridge_factory: Callable[[], Any] | None = None,
    ) -> None:
        self.data = data or GameData()
        self.bridge_factory = bridge_factory or (lambda: EngineBridge())
        self.runs: dict[str, RunState] = {}
        self.chaos_unlocked = False
        self.completed_runs = 0
        self.profile_path = self.data.root / "campaign_profile.json"
        self.saves_path = self.data.root / "saves"
        self.load_profile()

    # ------------------------------------------------------------------
    # Run creation and map generation
    # ------------------------------------------------------------------
    def start_run(
        self,
        route: str = "UZUMAKI",
        difficulty: int = 0,
        seed: int | None = None,
        chaos: bool = False,
        run_id: str | None = None,
    ) -> RunState:
        route = route.upper()
        if route not in ROUTE_CLANS:
            raise CampaignError(f"unknown route: {route}")
        if chaos or route == "CHAOS":
            if not self.chaos_unlocked:
                raise CampaignError("六道混血模式尚未解锁：先通关一次任意路线")
            route = "CHAOS"
            chaos = True
        if not 0 <= difficulty <= 5:
            raise CampaignError("difficulty must be 0..5")
        seed = int(seed if seed is not None else random.SystemRandom().randrange(1, 2**31 - 1))
        run = RunState(
            run_id=run_id or uuid.uuid4().hex[:12],
            seed=seed,
            route=route,
            difficulty=difficulty,
            chaos=chaos,
            hp=100,
            max_hp=100,
            ryo=100,
            base_chakra=3,
            deck=self._starter_deck(route, difficulty),
        )
        self._generate_map(run)
        self.runs[run.run_id] = run
        run.add_log(f"开始 {route} 路线，难度 Lv.{difficulty}，种子 {seed}")
        return run

    def start_endless(self, run_id: str) -> RunState:
        """Carry a completed run's deck/relics into the endless tower."""
        source = self._run(run_id)
        if not source.victory:
            raise CampaignError("endless mode requires a completed run")
        run = RunState(
            run_id=uuid.uuid4().hex[:12],
            seed=source.seed + 17011,
            route=source.route,
            difficulty=source.difficulty,
            chaos=source.chaos,
            act=4,
            hp=source.max_hp,
            max_hp=source.max_hp,
            ryo=source.ryo,
            base_chakra=6,
            deck=[CardInstance(card.card_id, card.upgraded) for card in source.deck],
            relics=list(source.relics),
            scrolls=list(source.scrolls),
            lost_eyes=source.lost_eyes,
            endless=True,
            endless_floor=1,
        )
        run.upgraded_ids = {card.card_id for card in run.deck if card.upgraded}
        run.permanent_tag_damage = dict(source.permanent_tag_damage)
        run.permanent_speed = source.permanent_speed
        run.retain_chakra_cap = source.retain_chakra_cap
        run.form_cost_deltas = dict(source.form_cost_deltas)
        self._generate_map(run)
        self.runs[run.run_id] = run
        run.add_log("进入无尽轮回塔第 1 层：敌人每层 HP/攻击 +15%")
        return run

    def _starter_deck(self, route: str, difficulty: int) -> list[CardInstance]:
        if route == "UCHIHA":
            ids = ["B01", "B01", "B01", "B02", "B02", "B03", "B03", "UC01", "UC17", "B04"]
        elif route == "CHAOS":
            ids = ["B01", "B01", "B02", "B02", "B03", "UZ01", "UC01", "UZ49", "UC17", "B04"]
        else:
            ids = ["B01", "B01", "B01", "B02", "B02", "B03", "B03", "UZ01", "UZ49", "B04"]
        deck = [CardInstance(card_id) for card_id in ids]
        if difficulty >= 2:
            deck.append(CardInstance("TOKEN_WANTED"))
        return deck

    def _generate_map(self, run: RunState) -> None:
        rng = random.Random(run.seed + run.act * 1009)
        layers: list[list[MapNode]] = []
        for layer_index in range(12):
            if layer_index == 11:
                kinds = ["BOSS"]
                count = 1
            elif layer_index == 0:
                count = 2
                kinds = ["COMBAT", "COMBAT"]
            else:
                count = rng.choice([2, 3])
                kinds = []
                for i in range(count):
                    if layer_index == 3 and i == 0:
                        kinds.append("REST")
                    elif layer_index == 5 and i == 0:
                        kinds.append("SHOP")
                    elif layer_index == 7 and i == 0:
                        kinds.append("ELITE")
                    elif layer_index == 9 and i == 0:
                        kinds.append("EVENT")
                    elif layer_index == 10 and i == 0:
                        kinds.append("REST")
                    else:
                        kinds.append(rng.choices(
                            ["COMBAT", "EVENT", "REST", "ELITE", "SHOP"],
                            weights=[48, 22, 12, 10, 8],
                            k=1,
                        )[0])
            nodes: list[MapNode] = []
            for i, kind in enumerate(kinds):
                enemy_id = self._pick_enemy(run, kind, rng)
                nodes.append(MapNode(
                    node_id=f"A{run.act}L{layer_index + 1}N{i + 1}",
                    layer=layer_index,
                    act=run.act,
                    kind=kind,
                    enemy_id=enemy_id,
                    data={"boss": kind == "BOSS"},
                ))
            layers.append(nodes)
        run.layers = layers
        run.layer = 0
        run.active_node = None
        run.pending = None

    def _pick_enemy(self, run: RunState, kind: str, rng: random.Random) -> str:
        if kind == "BOSS":
            if run.act == 1:
                return "BOSS1_UC" if run.route == "UCHIHA" else "BOSS1_UZ"
            if run.act == 2:
                return "BOSS2_UC" if run.route == "UCHIHA" else "BOSS2_UZ"
            if run.act == 3:
                return "BOSS3_UC" if run.route == "UCHIHA" else "BOSS3_UZ"
            return "BOSS4_ALL"
        pool = self.data.enemies_for(run.act, "MINION" if kind == "COMBAT" else "ELITE",
                                     run.route, run.chaos)
        return rng.choice(pool)["id"] if pool else ""

    # ------------------------------------------------------------------
    # Node selection and battle
    # ------------------------------------------------------------------
    def _run(self, run_id: str) -> RunState:
        run = self.runs.get(run_id)
        if run is None:
            raise CampaignError(f"run not found: {run_id}")
        return run

    def list_runs(self) -> list[dict[str, Any]]:
        result: list[dict[str, Any]] = []
        for run in reversed(list(self.runs.values())):
            result.append({
                "run_id": run.run_id,
                "route": run.route,
                "difficulty": run.difficulty,
                "chaos": run.chaos,
                "act": run.act,
                "layer": run.layer,
                "hp": run.hp,
                "max_hp": run.max_hp,
                "ryo": run.ryo,
                "lost_eyes": run.lost_eyes,
                "battle_active": run.battle is not None,
                "pending": run.pending.get("type") if run.pending else None,
                "victory": run.victory,
                "game_over": run.game_over,
                "endless": run.endless,
                "endless_floor": run.endless_floor,
            })
        return result

    def current_nodes(self, run_id: str) -> list[dict[str, Any]]:
        run = self._run(run_id)
        if run.active_node is not None:
            raise CampaignError("already inside a node")
        return [node.to_dict() for node in run.layers[run.layer]]

    def choose_node(self, run_id: str, node_id: str) -> dict[str, Any]:
        run = self._run(run_id)
        if run.game_over or run.victory:
            raise CampaignError("run is over")
        if run.active_node is not None:
            raise CampaignError("already inside a node")
        node = next((item for item in run.layers[run.layer] if item.node_id == node_id), None)
        if node is None:
            raise CampaignError(f"node not available: {node_id}")
        run.active_node = node
        run.add_log(f"进入 {NODE_LABELS[node.kind]} {node_id}")
        if node.kind in {"COMBAT", "ELITE", "BOSS"}:
            self._begin_battle(run, node)
            return {"node": node.to_dict(), "battle": run.battle.state()}
        if node.kind == "REST":
            run.pending = {"type": "REST", "options": self._rest_options(run)}
        elif node.kind == "SHOP":
            run.pending = {"type": "SHOP", "stock": self._shop_stock(run)}
        elif node.kind == "EVENT":
            event = self._pick_event(run)
            run.pending = {"type": "EVENT", "event": event}
        return run.to_dict()

    def _begin_battle(self, run: RunState, node: MapNode) -> None:
        if run.battle is not None:
            raise CampaignError("battle already active")
        if not node.enemy_id:
            raise CampaignError("node has no enemy")
        bridge = self.bridge_factory()
        relic_mods = self._relic_effects(run)
        scroll_slots = 2 if "R16" in run.relics else 1
        summon_slots = 2 if "R15" in run.relics else 1
        chakra_per_turn = run.base_chakra + int(relic_mods.get("chakra_per_turn", 0))
        start_chakra = chakra_per_turn + int(run.next_battle_mods.get("start_chakra", 0)) + int(run.flags.get("start_chakra_bonus", 0))
        setup = {
            "enemy_id": node.enemy_id,
            "player_max_hp": run.max_hp,
            "player_hp": run.hp,
            "player_lost_eyes": int(run.lost_eyes),
            "player_speed_bonus": int(run.permanent_speed),
            "retain_chakra_cap": int(run.retain_chakra_cap),
            "card_cost_deltas": dict(run.form_cost_deltas),
            "player_starting_chakra": start_chakra,
            "player_max_chakra": 10,
            "chakra_per_turn": chakra_per_turn,
            "opening_hand": 5,
            "draw_per_turn": 5,
            "deck": run.card_ids(),
            "scrolls": run.scrolls[:scroll_slots],
            "summon_slots": summon_slots,
            "seed": run.seed + run.act * 100 + run.layer,
        }
        if run.endless:
            scale = 1.15 ** (run.endless_floor - 1)
            setup["enemy_hp_scale"] = scale
            setup["enemy_damage_scale"] = scale
        bridge.start_battle(**setup)
        run.battle = bridge

        # Relic hooks that are easiest to express through the generic engine API.
        if int(relic_mods.get("first_turn_block", 0)) > 0:
            bridge.gain_block(int(relic_mods["first_turn_block"]))
        first_draw = int(relic_mods.get("first_turn_draw", 0)) + int(
            run.next_battle_mods.get("draw", 0)
        )
        if first_draw > 0:
            bridge.draw(first_draw)
        if int(relic_mods.get("start_mark", 0)) > 0:
            bridge.add_status("HIRAISHIN_MARK", int(relic_mods["start_mark"]), target="ENEMY")
        if int(relic_mods.get("clone_cap_bonus", 0)) > 0:
            bridge.modifier(clone_cap_bonus=int(relic_mods["clone_cap_bonus"]))
        if int(relic_mods.get("summon_duration_bonus", 0)) > 0:
            bridge.modifier(summon_duration_bonus=int(relic_mods["summon_duration_bonus"]))
        if int(relic_mods.get("scroll_cd_reduction", 0)) > 0:
            bridge.add_status("SCROLL_CD_REDUCTION", 1, value=int(relic_mods["scroll_cd_reduction"]))
        if run.flags.get("summon_upgrade"):
            bridge.add_status("SUMMON_EXTRA_ACTION", 1, value=1)

        status_hooks = {
            "tag_taijutsu": ("TAIJUTSU_FLAT", int(relic_mods.get("tag_damage", {}).get("TAIJUTSU", 0))),
            "tag_tool": ("TOOL_FLAT", int(relic_mods.get("tag_damage", {}).get("TOOL", 0))),
            "burn_bonus": ("BURN_BONUS", int(relic_mods.get("burn_bonus", 0))),
            "paralyze": ("PARALYZE_DAMAGE", int(relic_mods.get("paralyze_damage_pct", 0))),
            "first_big": ("FIRST_BIG_HIT_HALVE", 1 if relic_mods.get("first_big_hit_halve") else 0),
            "seal": ("SEAL_HEAL", int(relic_mods.get("seal_heal", 0))),
            "dodge_counter": ("DODGE_COUNTER", int(relic_mods.get("dodge_counter", 0))),
            "blindness_recovery": ("BLINDNESS_RECOVERY", int(relic_mods.get("blindness_recovery", 0))),
            "element": ("NINJUTSU_FLAT", int(relic_mods.get("element_damage", 0))),
            "heal_per_turn": ("HEAL_PER_TURN", int(relic_mods.get("heal_per_turn", 0))),
            "poison_immune": ("POISON_IMMUNE", 1 if relic_mods.get("poison_immune") else 0),
            "low_hp_chakra": ("LOW_HP_CHAKRA", int(relic_mods.get("low_hp_chakra", 0))),
            "low_hp_damage": ("LOW_HP_DAMAGE", int(relic_mods.get("low_hp_damage", 0))),
            "ultimate_discount": ("ULTIMATE_DISCOUNT", int(relic_mods.get("ultimate_discount", 0))),
            "cheat_death": ("CHEAT_DEATH", 1 if relic_mods.get("cheat_death") else 0),
            "clone_volley": ("CLONE_VOLLEY_BONUS", int(relic_mods.get("clone_volley_bonus", 0))),
        }
        for key, value in status_hooks.values():
            if value:
                bridge.add_status(key, 1, value=value)

        for tag, amount in run.permanent_tag_damage.items():
            if amount:
                bridge.add_status(f"{tag}_FLAT" if tag in {"TAIJUTSU", "NINJUTSU", "TOOL"} else "ALL_DAMAGE_FLAT",
                                  1, value=amount)
        for tag, amount in run.next_battle_mods.get("tag_damage", {}).items():
            bridge.add_status(f"{tag}_FLAT" if tag in {"TAIJUTSU", "NINJUTSU", "TOOL"} else "ALL_DAMAGE_FLAT",
                              1, value=amount)

        if node.kind == "BOSS" and run.difficulty >= 3:
            bridge.gain_block(15, target="ENEMY")
            bridge.add_status("CONTROL_IMMUNITY", 1, target="ENEMY", debuff=False)
        run.next_battle_mods = {}
        run.add_log(f"战斗开始：{node.enemy_id}")

    def battle_state(self, run_id: str) -> dict[str, Any]:
        run = self._run(run_id)
        if run.battle is None:
            raise CampaignError("no active battle")
        return run.battle.state()

    def battle_play(
        self,
        run_id: str,
        card_id: str = "",
        target: str = "ENEMY",
        hand_index: int | None = None,
        instance_id: str | None = None,
    ) -> dict[str, Any]:
        run = self._run(run_id)
        if run.battle is None:
            raise CampaignError("no active battle")
        upgraded = card_id in run.upgraded_ids
        result = run.battle.play(card_id, target=target, upgraded=upgraded,
                                 hand_index=hand_index, instance_id=instance_id)
        self._handle_battle_result(run, result)
        return result

    def battle_end_turn(self, run_id: str) -> dict[str, Any]:
        run = self._run(run_id)
        if run.battle is None:
            raise CampaignError("no active battle")
        result = run.battle.end_turn()
        self._handle_battle_result(run, result)
        return result

    def battle_use_scroll(self, run_id: str, card_id: str) -> dict[str, Any]:
        run = self._run(run_id)
        if run.battle is None:
            raise CampaignError("no active battle")
        result = run.battle.use_scroll(card_id)
        if result.get("state", {}).get("victory"):
            self._prepare_victory(run)
        elif result.get("state", {}).get("defeat"):
            run.hp = 0
            run.game_over = True
            if run.battle is not None:
                run.battle.close()
                run.battle = None
        return result

    def _handle_battle_result(self, run: RunState, result: Mapping[str, Any]) -> None:
        if result.get("victory"):
            self._prepare_victory(run)
        elif result.get("defeat"):
            run.hp = 0
            run.game_over = True
            run.add_log("战斗失败，本轮结束")
            if run.battle is not None:
                run.battle.close()
                run.battle = None

    def _prepare_victory(self, run: RunState) -> None:
        assert run.battle is not None
        node = run.active_node
        assert node is not None
        battle_log: list[str] = []
        try:
            final_state = run.battle.state()
            battle_log = list(final_state.get("log", []))
            run.hp = max(1, int(final_state.get("player", {}).get("hp", run.hp)))
            run.lost_eyes = max(0, min(2, int(final_state.get("lost_eyes", run.lost_eyes))))
        except Exception:
            pass
        if any("CHEAT_DEATH" in entry for entry in battle_log) and "R20" in run.relics:
            run.relics.remove("R20")
            run.add_log("火影斗笠已触发并消耗")
        run.battle.close()
        run.battle = None

        node_kind = node.kind
        gold = {"COMBAT": 25, "ELITE": 60, "BOSS": 100}.get(node_kind, 20)
        if node_kind == "ELITE":
            gold += 20
        if run.difficulty >= 4 and node_kind == "COMBAT":
            gold = int(gold * 0.8)
        double_reward = bool(run.flags.pop("double_next_reward", False))
        if double_reward:
            gold *= 2
        run.ryo += gold
        cards = self._reward_cards(run, node_kind, 3)
        relic = None
        if node_kind in {"ELITE", "BOSS"}:
            relic = self._roll_relic(run, "RARE" if node_kind == "ELITE" else "LEGENDARY")
            if relic:
                self._add_relic(run, relic)
            if double_reward:
                extra = self._roll_relic(run, None)
                if extra:
                    self._add_relic(run, extra)
        scroll = None
        if node_kind == "ELITE" and run.difficulty <= 2:
            scroll = self._roll_scroll(run)
            if scroll and len(run.scrolls) < (2 if "R16" in run.relics else 1):
                run.scrolls.append(scroll)
        run.pending = {
            "type": "REWARDS",
            "node_kind": node_kind,
            "gold": gold,
            "cards": cards,
            "relic": relic,
            "scroll": scroll,
        }
        run.hp = min(run.max_hp, run.hp)
        run.add_log(f"战斗胜利，获得 {gold} 两，三选一待领取")

    def claim_reward(self, run_id: str, card_id: str | None = None) -> dict[str, Any]:
        run = self._run(run_id)
        if not run.pending or run.pending.get("type") != "REWARDS":
            raise CampaignError("no reward pending")
        cards = run.pending.get("cards", [])
        if card_id is not None:
            if card_id not in cards:
                raise CampaignError("card is not in the reward choices")
            run.deck.append(CardInstance(card_id))
            run.add_log(f"获得卡牌 {card_id}")
        run.pending = None
        self._advance_after_node(run)
        return run.to_dict()

    # ------------------------------------------------------------------
    # Rest / shop / event
    # ------------------------------------------------------------------
    def _rest_options(self, run: RunState) -> list[dict[str, Any]]:
        heal_pct = 20 if run.difficulty >= 4 else 35
        return [
            {"id": "CAMP", "label": "露营休整", "description": f"恢复 {heal_pct}% 最大 HP"},
            {"id": "REFINE", "label": "忍术精炼", "description": "升级牌库中 1 张卡"},
            {"id": "PURIFY", "label": "查克拉提纯", "description": "移除牌库中 1 张废牌"},
            {"id": "TRAIN", "label": "血脉/秘术特训",
             "description": "max_hp +10 或首回合查克拉 +1（每章限 1 次）",
             "available": run.act not in run.train_used_acts},
        ]

    def rest_action(
        self,
        run_id: str,
        action: str,
        target_uid: str | None = None,
        choice: str | None = None,
    ) -> dict[str, Any]:
        run = self._run(run_id)
        if not run.pending or run.pending.get("type") != "REST":
            raise CampaignError("not at a rest node")
        action = action.upper()
        if action == "CAMP":
            heal_pct = 20 if run.difficulty >= 4 else 35
            bonus = 10 if "R02" in run.relics else 0
            amount = int(run.max_hp * heal_pct / 100) + bonus
            run.hp = min(run.max_hp, run.hp + amount)
            run.add_log(f"露营回复 {amount} HP")
        elif action == "REFINE":
            card = self._find_card(run, target_uid)
            if card is None:
                raise CampaignError("target card not found")
            card.upgraded = True
            run.upgraded_ids.add(card.card_id)
            run.add_log(f"升级 {card.card_id}")
        elif action == "PURIFY":
            card = self._find_card(run, target_uid)
            if card is None:
                raise CampaignError("target card not found")
            run.deck.remove(card)
            run.add_log(f"移除 {card.card_id}")
        elif action == "TRAIN":
            if run.act in run.train_used_acts:
                raise CampaignError("本章特训已经使用")
            if choice == "CHAKRA":
                run.base_chakra = min(6, run.base_chakra + 1)
                run.add_log("查克拉熟练度 +1")
            else:
                run.max_hp += 10
                run.hp += 10
                run.add_log("最大 HP +10")
            run.train_used_acts.add(run.act)
        else:
            raise CampaignError(f"unknown rest action: {action}")
        run.pending = None
        self._advance_after_node(run)
        return run.to_dict()

    def _shop_price(self, run: RunState, base: int) -> int:
        price = float(base)
        if run.difficulty >= 1:
            price *= 1.2
        if "R02" in run.relics:
            price *= 0.7
        if run.flags.get("shop_discount"):
            price *= max(0.0, 1.0 - float(run.flags["shop_discount"]))
        return max(1, int(round(price)))

    def _shop_stock(self, run: RunState) -> list[dict[str, Any]]:
        rng = random.Random(run.seed + run.act * 3001 + run.layer)
        cards = self.data.eligible_cards(run.route, run.act, run.chaos)
        rng.shuffle(cards)
        stock: list[dict[str, Any]] = []
        for card in cards[:3]:
            tier = int(card.get("unlock_tier", 1))
            stock.append({"kind": "CARD", "id": card["id"], "name": card["name"],
                          "price": self._shop_price(run, 35 + tier * 20)})
        relic = self._roll_relic(run, None)
        if relic:
            stock.append({"kind": "RELIC", "id": relic,
                          "name": self.data.relic_by_id[relic]["name"],
                          "price": self._shop_price(run, 120)})
        scroll = self._roll_scroll(run) if len(run.scrolls) < (2 if "R16" in run.relics else 1) else None
        if scroll:
            stock.append({"kind": "SCROLL", "id": scroll,
                          "name": self.data.card_by_id[scroll]["name"],
                          "price": self._shop_price(run, 70)})
        stock.append({"kind": "REMOVE", "id": "REMOVE", "name": "付费移除 1 张废牌",
                      "price": self._shop_price(run, 60)})
        stock.append({"kind": "HEAL", "id": "HEAL", "name": "恢复 25% 最大 HP",
                      "price": self._shop_price(run, 40)})
        if run.lost_eyes > 0:
            stock.append({"kind": "EYE", "id": "RESTORE_EYE", "name": "移植备用写轮眼",
                          "price": 120})
        return stock

    def shop_buy(self, run_id: str, item_id: str) -> dict[str, Any]:
        run = self._run(run_id)
        if not run.pending or run.pending.get("type") != "SHOP":
            raise CampaignError("not at a shop")
        stock = run.pending.get("stock", [])
        item = next((entry for entry in stock if entry.get("id") == item_id), None)
        if item is None:
            raise CampaignError("shop item not found")
        price = int(item["price"])
        if run.ryo < price:
            raise CampaignError("not enough ryo")
        kind = item["kind"]
        if kind == "CARD":
            run.deck.append(CardInstance(item["id"]))
        elif kind == "RELIC":
            self._add_relic(run, item["id"])
        elif kind == "SCROLL":
            run.scrolls.append(item["id"])
        elif kind == "REMOVE":
            target = next((card for card in run.deck if card.card_id.startswith("TOKEN_")
                           or card.card_id in {"B01", "B02", "B03", "B04"}), None)
            if target is None:
                raise CampaignError("no removable card")
            run.deck.remove(target)
        elif kind == "HEAL":
            run.hp = min(run.max_hp, run.hp + int(run.max_hp * 0.25))
        elif kind == "EYE":
            if run.lost_eyes <= 0:
                raise CampaignError("eyes are already intact")
            run.lost_eyes -= 1
        else:
            raise CampaignError("unknown shop item")
        run.ryo -= price
        stock.remove(item)
        run.add_log(f"商店购买 {item['name']}，花费 {price} 两")
        return run.to_dict()

    def leave_shop(self, run_id: str) -> dict[str, Any]:
        run = self._run(run_id)
        if not run.pending or run.pending.get("type") != "SHOP":
            raise CampaignError("not at a shop")
        run.pending = None
        self._advance_after_node(run)
        return run.to_dict()

    def _pick_event(self, run: RunState) -> dict[str, Any]:
        rng = random.Random(run.seed + run.act * 5003 + run.layer)
        event = rng.choice(self.data.events)
        return event

    def event_action(self, run_id: str, option_id: str) -> dict[str, Any]:
        run = self._run(run_id)
        if not run.pending or run.pending.get("type") != "EVENT":
            raise CampaignError("not at an event")
        event = run.pending["event"]
        option = next((item for item in event["options"] if item["id"] == option_id), None)
        if option is None:
            raise CampaignError("event option not found")
        rng = random.Random(run.seed + run.act * 7001 + run.layer + ord(option_id))
        self._apply_event_effects(run, option.get("effects", {}), rng)
        run.pending = None
        if run.flags.pop("forced_elite", False):
            pool = self.data.enemies_for(run.act, "ELITE", run.route, run.chaos)
            if pool:
                forced = MapNode("FORCED_ELITE", run.layer, run.act, "ELITE",
                                 rng.choice(pool)["id"], {"forced": True})
                run.active_node = forced
                self._begin_battle(run, forced)
                return run.to_dict()
        self._advance_after_node(run)
        return run.to_dict()

    def _apply_event_effects(self, run: RunState, effects: Mapping[str, Any], rng: random.Random) -> None:
        if "gold" in effects:
            run.ryo = max(0, run.ryo + int(effects["gold"]))
        if "heal_full" in effects:
            run.hp = run.max_hp
        if "heal_percent" in effects:
            run.hp = min(run.max_hp, run.hp + int(run.max_hp * int(effects["heal_percent"]) / 100))
        if "heal_flat" in effects:
            run.hp = min(run.max_hp, run.hp + int(effects["heal_flat"]))
        if "lose_hp_percent" in effects:
            run.hp = max(1, run.hp - int(run.hp * int(effects["lose_hp_percent"]) / 100))
        if "lose_hp_flat" in effects:
            run.hp = max(1, run.hp - int(effects["lose_hp_flat"]))
        if "max_hp" in effects:
            run.max_hp = max(1, run.max_hp + int(effects["max_hp"]))
            run.hp = min(run.hp, run.max_hp)
        if "tag_damage" in effects:
            for tag, amount in effects["tag_damage"].items():
                run.permanent_tag_damage[tag] = run.permanent_tag_damage.get(tag, 0) + int(amount)
        if "next_battle_draw" in effects:
            run.next_battle_mods["draw"] = int(effects["next_battle_draw"])
        if "next_battle_damage" in effects:
            run.next_battle_mods.setdefault("tag_damage", {})["ALL"] = int(effects["next_battle_damage"])
        if "start_chakra_bonus" in effects:
            run.flags["start_chakra_bonus"] = int(effects["start_chakra_bonus"])
        if "retain_chakra_cap" in effects:
            run.retain_chakra_cap = max(0, run.retain_chakra_cap + int(effects["retain_chakra_cap"]))
        if "speed" in effects:
            run.permanent_speed += int(effects["speed"])
        if "summon_upgrade" in effects:
            run.flags["summon_upgrade"] = True
        if "double_next_reward" in effects:
            run.flags["double_next_reward"] = True
        if "curse_card" in effects:
            for _ in range(int(effects["curse_card"])):
                run.deck.append(CardInstance("TOKEN_CELL"))
        if "remove_curse" in effects:
            run.deck = [card for card in run.deck if not card.card_id.startswith("TOKEN_")]
        if "remove_card" in effects:
            target = next((card for card in run.deck if card.card_id in {"B01", "B02", "B03", "B04"}
                           or card.card_id.startswith("TOKEN_")), run.deck[0] if run.deck else None)
            if target:
                run.deck.remove(target)
        if "upgrade_random" in effects:
            candidates = [card for card in run.deck if not card.upgraded]
            if candidates:
                card = rng.choice(candidates)
                card.upgraded = True
                run.upgraded_ids.add(card.card_id)
        if "upgrade_tag" in effects:
            tag = effects["upgrade_tag"]
            for card in run.deck:
                data = self.data.card_by_id.get(card.card_id, {})
                if tag in data.get("tags", []) or data.get("type") == tag:
                    card.upgraded = True
                    run.upgraded_ids.add(card.card_id)
        if "add_card_tag" in effects:
            pool = [
                card for card in self.data.eligible_cards(run.route, run.act, run.chaos)
                if effects["add_card_tag"] in card.get("tags", [])
            ]
            if pool:
                run.deck.append(CardInstance(rng.choice(pool)["id"]))
        if "add_card_id" in effects:
            run.deck.append(CardInstance(effects["add_card_id"]))
        if "add_random_rarity" in effects:
            pool = [
                card for card in self.data.eligible_cards(run.route, run.act, run.chaos)
                if card.get("unlock_tier", 1) >= 4
            ]
            if pool:
                run.deck.append(CardInstance(rng.choice(pool)["id"]))
        if "add_random_type" in effects:
            if effects["add_random_type"] == "SCROLL":
                pool = [card for card in self.data.cards if card.get("type") == "SCROLL"]
            else:
                pool = [
                    card for card in self.data.eligible_cards(run.route, run.act, run.chaos)
                    if card.get("type") == effects["add_random_type"]
                ]
            if pool:
                count = int(effects.get("add_count", 1))
                for _ in range(count):
                    chosen = rng.choice(pool)["id"]
                    if effects["add_random_type"] == "SCROLL":
                        if len(run.scrolls) < (2 if "R16" in run.relics else 1):
                            run.scrolls.append(chosen)
                    else:
                        run.deck.append(CardInstance(chosen))
        if "relic_random" in effects:
            relic = effects["relic_random"]
            self._add_relic(run, relic)
        if "relic_rarity" in effects:
            relic = self._roll_relic(run, effects["relic_rarity"])
            if relic:
                self._add_relic(run, relic)
        if "gamble" in effects:
            if rng.random() < 0.5:
                run.ryo += 150
                relic = self._roll_relic(run, None)
                if relic:
                    self._add_relic(run, relic)
                run.add_log("赌赢了：150 两 + 秘宝")
            else:
                run.ryo = 0
                run.add_log("赌输了：失去所有金币")
        if "elite_encounter" in effects:
            run.add_log("事件触发精英战（下一节点将直接进入精英战）")
            run.flags["forced_elite"] = True
        if "discount_form" in effects:
            for card in run.deck:
                data = self.data.card_by_id.get(card.card_id, {})
                if data.get("type") == "FORM" and card.card_id not in run.form_cost_deltas:
                    run.form_cost_deltas[card.card_id] = -int(effects["discount_form"])
                    break
        if "shop_discount" in effects:
            run.flags["shop_discount"] = float(effects["shop_discount"])
        run.add_log(f"事件结算：{json.dumps(effects, ensure_ascii=False)}")

    # ------------------------------------------------------------------
    # Rewards, relics and progression
    # ------------------------------------------------------------------
    def _reward_cards(self, run: RunState, kind: str, count: int) -> list[str]:
        exclude_high = run.difficulty >= 4 and kind == "COMBAT"
        pool = self.data.eligible_cards(run.route, run.act, run.chaos,
                                        exclude_tier3_plus=exclude_high)
        if kind in {"ELITE", "BOSS"}:
            high = [card for card in pool if int(card.get("unlock_tier", 1)) >= 2]
            if high:
                pool = high + pool
        rng = random.Random(run.seed + run.act * 9001 + run.layer + len(run.deck))
        rng.shuffle(pool)
        result: list[str] = []
        for card in pool:
            if card["id"] not in result:
                result.append(card["id"])
            if len(result) >= count:
                break
        while len(result) < count and self.data.cards:
            candidate = rng.choice(self.data.cards)["id"]
            if candidate not in result:
                result.append(candidate)
        return result

    def _roll_relic(self, run: RunState, rarity: str | None) -> str | None:
        owned = set(run.relics)
        allowed = {"ANY", run.route}
        candidates = [
            relic for relic in self.data.relics
            if relic["id"] not in owned
            and relic.get("route", "ANY") in allowed
            and (rarity is None or relic.get("rarity") == rarity)
        ]
        if not candidates:
            candidates = [relic for relic in self.data.relics if relic["id"] not in owned]
        if not candidates:
            return None
        rng = random.Random(run.seed + run.act * 11003 + run.layer + len(owned))
        return rng.choice(candidates)["id"]

    def _roll_scroll(self, run: RunState) -> str | None:
        scrolls = [card for card in self.data.cards if card.get("type") == "SCROLL"]
        if not scrolls:
            return None
        rng = random.Random(run.seed + run.act * 13001 + run.layer + len(run.scrolls))
        return rng.choice(scrolls)["id"]

    def _add_relic(self, run: RunState, relic_id: str) -> None:
        if relic_id in run.relics or relic_id not in self.data.relic_by_id:
            return
        run.relics.append(relic_id)
        effects = self.data.relic_by_id[relic_id].get("effects", {})
        if "max_hp_delta" in effects:
            run.max_hp = max(1, run.max_hp + int(effects["max_hp_delta"]))
            run.hp = min(run.hp, run.max_hp)
        run.add_log(f"获得秘宝 {self.data.relic_by_id[relic_id]['name']}")

    def _relic_effects(self, run: RunState) -> dict[str, Any]:
        merged: dict[str, Any] = {}
        for relic_id in run.relics:
            relic = self.data.relic_by_id.get(relic_id)
            if not relic:
                continue
            for key, value in relic.get("effects", {}).items():
                if key == "tag_damage":
                    target = merged.setdefault("tag_damage", {})
                    for tag, amount in value.items():
                        target[tag] = target.get(tag, 0) + int(amount)
                elif isinstance(value, bool):
                    merged[key] = bool(merged.get(key, False) or value)
                elif isinstance(value, (int, float)):
                    merged[key] = merged.get(key, 0) + value
                else:
                    merged[key] = value
        return merged

    def _advance_after_node(self, run: RunState) -> None:
        node = run.active_node
        if node is None:
            return
        was_boss = node.kind == "BOSS"
        run.active_node = None
        if was_boss:
            if run.endless:
                run.endless_floor += 1
                run.hp = run.max_hp
                self._generate_map(run)
                run.add_log(f"无尽轮回塔第 {run.endless_floor} 层")
                return
            if run.act >= 4:
                if run.difficulty >= 5 and not run.true_final_done:
                    run.true_final_done = True
                    final_enemy = "BOSS4_TRUE_UC" if run.route == "UCHIHA" else "BOSS4_TRUE_UZ"
                    final_node = MapNode("TRUE_FINAL", 11, 4, "BOSS", final_enemy,
                                         {"boss": True, "true_final": True})
                    run.active_node = final_node
                    run.add_log("修罗终局：终结谷宿命对决")
                    self._begin_battle(run, final_node)
                    return
                run.victory = True
                run.game_over = True
                self.chaos_unlocked = True
                self.completed_runs += 1
                self.save_profile()
                run.add_log("通关！六道混血模式已解锁")
                try:
                    self.save_game(run.run_id, f"victory-{run.run_id[:8]}")
                except CampaignError:
                    pass
                return
            run.act += 1
            run.layer = 0
            run.hp = run.max_hp
            run.base_chakra = min(6, run.base_chakra + 1)
            self._generate_map(run)
            run.add_log(f"进入第 {run.act} 章，查克拉上限提升至 {run.base_chakra}")
            return
        run.layer += 1
        if run.layer >= len(run.layers):
            run.layer = len(run.layers) - 1

    # ------------------------------------------------------------------
    # Helpers
    # ------------------------------------------------------------------
    def _find_card(self, run: RunState, uid: str | None) -> CardInstance | None:
        if uid is None:
            return None
        return next((card for card in run.deck if card.uid == uid), None)

    # ------------------------------------------------------------------
    # Save / load (map-boundary snapshots)
    # ------------------------------------------------------------------
    def save_game(self, run_id: str, slot: str | None = None) -> dict[str, Any]:
        run = self._run(run_id)
        if run.battle is not None or run.active_node is not None or run.pending is not None:
            raise CampaignError("只能在战役地图界面存档")
        slot = self._safe_slot(slot or run.run_id)
        self.saves_path.mkdir(parents=True, exist_ok=True)
        payload = {
            "version": 1,
            "run": {
                "run_id": run.run_id,
                "seed": run.seed,
                "route": run.route,
                "difficulty": run.difficulty,
                "chaos": run.chaos,
                "act": run.act,
                "layer": run.layer,
                "max_hp": run.max_hp,
                "hp": run.hp,
                "ryo": run.ryo,
                "base_chakra": run.base_chakra,
                "deck": [card.to_dict() for card in run.deck],
                "relics": list(run.relics),
                "scrolls": list(run.scrolls),
                "lost_eyes": int(run.lost_eyes),
                "layers": [[node.to_dict() for node in layer] for layer in run.layers],
                "game_over": run.game_over,
                "victory": run.victory,
                "true_final_done": run.true_final_done,
                "endless": run.endless,
                "endless_floor": run.endless_floor,
                "train_used_acts": sorted(run.train_used_acts),
                "upgraded_ids": sorted(run.upgraded_ids),
                "permanent_tag_damage": dict(run.permanent_tag_damage),
                "permanent_speed": run.permanent_speed,
                "retain_chakra_cap": run.retain_chakra_cap,
                "form_cost_deltas": dict(run.form_cost_deltas),
                "next_battle_mods": dict(run.next_battle_mods),
                "flags": dict(run.flags),
                "log": list(run.log),
            },
        }
        path = self.saves_path / f"{slot}.json"
        path.write_text(json.dumps(payload, ensure_ascii=False, indent=2), encoding="utf-8")
        run.add_log(f"已存档：{slot}")
        return {"slot": slot, "run_id": run.run_id}

    def list_saves(self) -> list[dict[str, Any]]:
        if not self.saves_path.is_dir():
            return []
        result: list[dict[str, Any]] = []
        for path in sorted(self.saves_path.glob("*.json")):
            try:
                payload = json.loads(path.read_text(encoding="utf-8"))
                run = payload.get("run", {})
            except (OSError, json.JSONDecodeError):
                continue
            result.append({
                "slot": path.stem,
                "run_id": run.get("run_id", ""),
                "route": run.get("route", "UZUMAKI"),
                "difficulty": int(run.get("difficulty", 0)),
                "act": int(run.get("act", 1)),
                "layer": int(run.get("layer", 0)),
                "hp": int(run.get("hp", 0)),
                "max_hp": int(run.get("max_hp", 0)),
                "victory": bool(run.get("victory", False)),
                "endless": bool(run.get("endless", False)),
                "endless_floor": int(run.get("endless_floor", 1)),
                "deck_size": len(run.get("deck", [])),
                "lost_eyes": int(run.get("lost_eyes", 0)),
            })
        return result

    def load_game(self, slot: str) -> RunState:
        slot = self._safe_slot(slot)
        path = self.saves_path / f"{slot}.json"
        if not path.is_file():
            raise CampaignError(f"存档不存在：{slot}")
        payload = json.loads(path.read_text(encoding="utf-8")).get("run", {})
        layers = []
        for raw_layer in payload.get("layers", []):
            layer = []
            for raw in raw_layer:
                layer.append(MapNode(
                    node_id=raw["id"],
                    layer=int(raw["layer"]),
                    act=int(raw["act"]),
                    kind=raw["kind"],
                    enemy_id=raw.get("enemy_id", ""),
                    data=dict(raw.get("data", {})),
                ))
            layers.append(layer)
        run = RunState(
            run_id=payload["run_id"],
            seed=int(payload["seed"]),
            route=payload["route"],
            difficulty=int(payload.get("difficulty", 0)),
            chaos=bool(payload.get("chaos", False)),
            act=int(payload.get("act", 1)),
            layer=int(payload.get("layer", 0)),
            max_hp=int(payload.get("max_hp", 100)),
            hp=int(payload.get("hp", 100)),
            ryo=int(payload.get("ryo", 0)),
            base_chakra=int(payload.get("base_chakra", 3)),
            deck=[CardInstance(card["card_id"], bool(card.get("upgraded")),
                               card.get("uid") or uuid.uuid4().hex[:10])
                  for card in payload.get("deck", [])],
            relics=list(payload.get("relics", [])),
            scrolls=list(payload.get("scrolls", [])),
            lost_eyes=max(0, min(2, int(payload.get("lost_eyes", 0)))),
            layers=layers,
            game_over=bool(payload.get("game_over", False)),
            victory=bool(payload.get("victory", False)),
            true_final_done=bool(payload.get("true_final_done", False)),
            endless=bool(payload.get("endless", False)),
            endless_floor=int(payload.get("endless_floor", 1)),
            train_used_acts=set(int(value) for value in payload.get("train_used_acts", [])),
            upgraded_ids=set(payload.get("upgraded_ids", [])),
            permanent_tag_damage=dict(payload.get("permanent_tag_damage", {})),
            permanent_speed=int(payload.get("permanent_speed", 0)),
            retain_chakra_cap=max(0, int(payload.get("retain_chakra_cap", 0))),
            form_cost_deltas=dict(payload.get("form_cost_deltas", {})),
            next_battle_mods=dict(payload.get("next_battle_mods", {})),
            flags=dict(payload.get("flags", {})),
            log=list(payload.get("log", [])),
        )
        self.runs[run.run_id] = run
        run.add_log(f"读取存档：{slot}")
        return run

    @staticmethod
    def _safe_slot(slot: str) -> str:
        safe = "".join(ch for ch in str(slot) if ch.isalnum() or ch in {"_", "-"})
        if not safe:
            raise CampaignError("invalid save slot")
        return safe[:48]

    def save_profile(self) -> None:
        payload = {"chaos_unlocked": self.chaos_unlocked, "completed_runs": self.completed_runs}
        self.profile_path.write_text(json.dumps(payload, ensure_ascii=False, indent=2), encoding="utf-8")

    def load_profile(self) -> None:
        if not self.profile_path.is_file():
            return
        try:
            payload = json.loads(self.profile_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            return
        self.chaos_unlocked = bool(payload.get("chaos_unlocked", False))
        self.completed_runs = int(payload.get("completed_runs", 0))


# ---------------------------------------------------------------------------
# Optional FastAPI surface
# ---------------------------------------------------------------------------
try:  # pragma: no cover - exercised only when FastAPI is installed
    from fastapi import FastAPI, HTTPException
except Exception:  # pragma: no cover
    FastAPI = None  # type: ignore
    HTTPException = None  # type: ignore

manager = CampaignManager()
app = None

if FastAPI is not None:
    app = FastAPI(title="Naruto Roguelike Campaign API", version="0.2.0")

    def _run_or_400(run_id: str) -> RunState:
        try:
            return manager._run(run_id)
        except CampaignError as error:
            raise HTTPException(status_code=404, detail=str(error)) from error

    @app.get("/health")
    def health() -> dict[str, Any]:
        return {"ok": True, "chaos_unlocked": manager.chaos_unlocked,
                "cards": len(manager.data.cards), "enemies": len(manager.data.enemies)}

    @app.get("/glossary")
    @app.get("/api/glossary")
    def glossary() -> dict[str, Any]:
        return manager.data.glossary

    @app.get("/ui-keys")
    @app.get("/api/ui-keys")
    def ui_keys() -> dict[str, Any]:
        return manager.data.ui_keys

    @app.get("/catalog/cards")
    def catalog_cards() -> list[dict[str, Any]]:
        return manager.data.cards

    @app.get("/catalog/tokens")
    def catalog_tokens() -> list[dict[str, Any]]:
        return manager.data.tokens

    @app.get("/catalog/relics")
    def catalog_relics() -> list[dict[str, Any]]:
        return manager.data.relics

    @app.get("/catalog/events")
    def catalog_events() -> list[dict[str, Any]]:
        return manager.data.events

    @app.post("/runs")
    def create_run(payload: dict[str, Any]) -> dict[str, Any]:
        try:
            run = manager.start_run(
                route=str(payload.get("route", "UZUMAKI")),
                difficulty=int(payload.get("difficulty", 0)),
                seed=payload.get("seed"),
                chaos=bool(payload.get("chaos", False)),
            )
        except CampaignError as error:
            raise HTTPException(status_code=400, detail=str(error)) from error
        return run.to_dict()

    @app.get("/runs")
    def list_runs() -> list[dict[str, Any]]:
        return manager.list_runs()

    @app.get("/runs/{run_id}")
    def get_run(run_id: str) -> dict[str, Any]:
        run = _run_or_400(run_id)
        return run.to_dict()

    @app.get("/runs/{run_id}/battle")
    def get_battle(run_id: str) -> dict[str, Any]:
        try:
            return manager.battle_state(run_id)
        except CampaignError as error:
            raise HTTPException(status_code=400, detail=str(error)) from error

    @app.get("/saves")
    def saves() -> list[dict[str, Any]]:
        return manager.list_saves()

    @app.post("/runs/{run_id}/save")
    def save_run(run_id: str, payload: dict[str, Any]) -> dict[str, Any]:
        try:
            return manager.save_game(run_id, payload.get("slot"))
        except CampaignError as error:
            raise HTTPException(status_code=400, detail=str(error)) from error

    @app.post("/saves/load")
    def load_save(payload: dict[str, Any]) -> dict[str, Any]:
        try:
            run = manager.load_game(str(payload.get("slot", "")))
        except CampaignError as error:
            raise HTTPException(status_code=400, detail=str(error)) from error
        return run.to_dict()

    @app.post("/runs/{run_id}/endless")
    def endless(run_id: str) -> dict[str, Any]:
        try:
            run = manager.start_endless(run_id)
        except CampaignError as error:
            raise HTTPException(status_code=400, detail=str(error)) from error
        return run.to_dict()

    @app.post("/runs/{run_id}/node")
    def choose_node(run_id: str, payload: dict[str, Any]) -> dict[str, Any]:
        try:
            return manager.choose_node(run_id, str(payload.get("node_id", "")))
        except CampaignError as error:
            raise HTTPException(status_code=400, detail=str(error)) from error

    @app.post("/runs/{run_id}/battle/play")
    def play_card(run_id: str, payload: dict[str, Any]) -> dict[str, Any]:
        try:
            hand_index = payload.get("hand_index")
            return manager.battle_play(
                run_id,
                str(payload.get("card_id", "")),
                str(payload.get("target", "ENEMY")),
                int(hand_index) if hand_index is not None else None,
                str(payload["instance_id"]) if payload.get("instance_id") else None,
            )
        except (CampaignError, EngineError) as error:
            raise HTTPException(status_code=400, detail=str(error)) from error

    @app.post("/runs/{run_id}/battle/end-turn")
    def end_turn(run_id: str) -> dict[str, Any]:
        try:
            return manager.battle_end_turn(run_id)
        except (CampaignError, EngineError) as error:
            raise HTTPException(status_code=400, detail=str(error)) from error

    @app.post("/runs/{run_id}/battle/scroll")
    def use_scroll(run_id: str, payload: dict[str, Any]) -> dict[str, Any]:
        try:
            return manager.battle_use_scroll(run_id, str(payload.get("card_id", "")))
        except (CampaignError, EngineError) as error:
            raise HTTPException(status_code=400, detail=str(error)) from error

    @app.post("/runs/{run_id}/reward")
    def claim_reward(run_id: str, payload: dict[str, Any]) -> dict[str, Any]:
        try:
            return manager.claim_reward(run_id, payload.get("card_id"))
        except CampaignError as error:
            raise HTTPException(status_code=400, detail=str(error)) from error

    @app.post("/runs/{run_id}/rest")
    def rest(run_id: str, payload: dict[str, Any]) -> dict[str, Any]:
        try:
            return manager.rest_action(run_id, str(payload.get("action", "")),
                                       payload.get("target_uid"), payload.get("choice"))
        except CampaignError as error:
            raise HTTPException(status_code=400, detail=str(error)) from error

    @app.post("/runs/{run_id}/shop/buy")
    def shop_buy(run_id: str, payload: dict[str, Any]) -> dict[str, Any]:
        try:
            return manager.shop_buy(run_id, str(payload.get("item_id", "")))
        except CampaignError as error:
            raise HTTPException(status_code=400, detail=str(error)) from error

    @app.post("/runs/{run_id}/shop/leave")
    def shop_leave(run_id: str) -> dict[str, Any]:
        try:
            return manager.leave_shop(run_id)
        except CampaignError as error:
            raise HTTPException(status_code=400, detail=str(error)) from error

    @app.post("/runs/{run_id}/event")
    def event(run_id: str, payload: dict[str, Any]) -> dict[str, Any]:
        try:
            return manager.event_action(run_id, str(payload.get("option_id", "")))
        except CampaignError as error:
            raise HTTPException(status_code=400, detail=str(error)) from error


def main() -> None:  # pragma: no cover
    if app is None:
        raise SystemExit("FastAPI is not installed. pip install fastapi uvicorn")
    import uvicorn

    uvicorn.run(app, host="127.0.0.1", port=8000)


if __name__ == "__main__":  # pragma: no cover
    main()
