#!/usr/bin/env python3
"""Unit tests for the pure-Python campaign layer (no FastAPI required)."""

from __future__ import annotations

import random
import re
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from campaign_manager import (  # noqa: E402
    CampaignError,
    CampaignManager,
    CardInstance,
    GameData,
    NODE_LABELS,
)


class FakeBridge:
    def __init__(self) -> None:
        self.setup: dict | None = None
        self.statuses: list[tuple] = []
        self.closed = False
        self.events: list[dict] = []
        self.last_state = {
            "turn": 1,
            "player": {"hp": 100, "max_hp": 100},
            "enemy": {"hp": 40, "max_hp": 40},
            "hand": [],
            "log": [],
        }

    def start_battle(self, **setup):
        self.setup = setup
        return {"ok": True, "state": self.last_state}

    def state(self):
        return self.last_state

    def gain_block(self, amount, target="PLAYER"):
        self.events.append({"kind": "block", "amount": amount, "target": target})

    def draw(self, amount=1):
        self.events.append({"kind": "draw", "amount": amount})

    def add_status(self, key, stacks=1, duration=0, value=0, target="PLAYER", debuff=True):
        self.statuses.append((target, key, stacks, duration, value, debuff))

    def modifier(self, **values):
        self.events.append({"kind": "modifier", **values})

    def play(self, card_id="", target="ENEMY", upgraded=False, hand_index=None, instance_id=None):
        self.events.append({"kind": "play", "card": card_id, "hand_index": hand_index,
                            "instance_id": instance_id})
        return {"ok": True, "damage": 10, "victory": True, "state": self.last_state}

    def end_turn(self):
        return {"ok": True, "victory": False, "defeat": False, "state": self.last_state}

    def use_scroll(self, card_id):
        return {"ok": True, "state": self.last_state}

    def close(self):
        self.closed = True


class CampaignTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.data = GameData()

    @classmethod
    def tearDownClass(cls) -> None:
        profile = cls.data.root / "campaign_profile.json"
        if profile.exists():
            profile.unlink()

    def setUp(self) -> None:
        profile = self.data.root / "campaign_profile.json"
        if profile.exists():
            profile.unlink()

    def test_data_loads(self) -> None:
        self.assertEqual(len(self.data.cards), 232)
        self.assertEqual(len(self.data.enemies), 37)
        self.assertEqual(len(self.data.relics), 20)
        self.assertEqual(len(self.data.events), 12)
        self.assertEqual(len(self.data.tokens), 5)
        self.assertGreaterEqual(len(self.data.glossary["entries"]), 36)
        self.assertTrue(all(card.get("description") for card in self.data.cards))
        self.assertTrue(all(isinstance(card.get("keywords"), list) for card in self.data.cards))
        b14 = next(card for card in self.data.cards if card["id"] == "B14")
        self.assertEqual(b14["keywords"], ["PHANTOM_EVASION"])
        self.assertIn("不计入影分身数量", b14["description"])

    def test_all_status_keys_are_documented(self) -> None:
        keys: set[str] = set(self.data.ui_keys["labels"]) | set(self.data.ui_keys["attributes"])
        for group in ((self.data.cards, "cards"), (self.data.enemies, "enemies")):
            for item in group[0]:
                for effect in item.get("effects", []):
                    if effect.get("action") in {
                        "ADD_STATUS", "AMPLIFY_STATUS", "CONSUME_STATUS", "REMOVE_STATUS", "DETONATE_STATUS"
                    }:
                        key = effect.get("key") or effect.get("status")
                        if key:
                            keys.add(key)
                for skill in item.get("skills", {}).values():
                    for effect in skill.get("effects", []):
                        if effect.get("action") in {
                            "ADD_STATUS", "AMPLIFY_STATUS", "CONSUME_STATUS", "REMOVE_STATUS", "DETONATE_STATUS"
                        }:
                            key = effect.get("key") or effect.get("status")
                            if key:
                                keys.add(key)
        types_header = (self.data.root.parent / "include" / "naruto" / "Types.hpp").read_text(encoding="utf-8")
        keys.update(re.findall(r'inline constexpr const char\* k\w+\s*=\s*"([A-Z0-9_]+)"', types_header))
        for source_path in (self.data.root.parent / "src").glob("*.cpp"):
            source = source_path.read_text(encoding="utf-8")
            for match in re.finditer(
                r'(?:hasStatus|value|totalValue|statusStacks|addStatus|removeStatus|consumeStatus)\([^\n;]*?"([A-Z][A-Z0-9_]{2,})"',
                source,
            ):
                if match.group(1) != "PLAYER":
                    keys.add(match.group(1))
        keys.update({"DAMAGE_REDUCTION", "CHAKRA_DELTA", "LOST_EYES"})

        glossary_keys = {entry["key"] for entry in self.data.glossary["entries"]}
        aliases = {
            alias: entry["key"]
            for entry in self.data.glossary["entries"]
            for alias in entry.get("aliases", [])
        }
        aliases.update(self.data.ui_keys.get("aliases", {}))
        missing_glossary = sorted(key for key in keys if key not in glossary_keys and key not in aliases)
        missing_ui = sorted(
            key for key in keys
            if key not in self.data.ui_keys["labels"] and key not in self.data.ui_keys["attributes"]
        )
        self.assertEqual(missing_glossary, [], f"unglossed status keys: {missing_glossary}")
        self.assertEqual(missing_ui, [], f"untranslated UI status keys: {missing_ui}")
        self.assertTrue(all(entry["description"] for entry in self.data.glossary["entries"]))
        forbidden = ("战斗中生效的状态/属性修正", "具体数值以当前徽章显示为准", "万能占位",
                     "占位", "待补充", "暂无说明", "通用说明")
        for entry in self.data.glossary["entries"]:
            self.assertFalse(any(text in entry["description"] for text in forbidden),
                             f"placeholder glossary text: {entry['key']}")
            self.assertGreaterEqual(len(entry["description"].strip()), 12,
                                    f"too-short glossary text: {entry['key']}")
            self.assertNotRegex(entry["name"], r"^[A-Za-z0-9_ ]+$",
                                f"untranslated glossary name: {entry['key']}")

    def test_lost_eyes_cross_battle_and_shop(self) -> None:
        manager = CampaignManager(self.data, bridge_factory=FakeBridge)
        run = manager.start_run(route="UCHIHA", seed=91)
        run.lost_eyes = 1
        self.assertEqual(run.to_dict()["lost_eyes"], 1)
        run.pending = {"type": "SHOP", "stock": [
            {"kind": "EYE", "id": "RESTORE_EYE", "name": "移植备用写轮眼", "price": 120}
        ]}
        run.ryo = 500
        manager.shop_buy(run.run_id, "RESTORE_EYE")
        self.assertEqual(run.lost_eyes, 0)

        run.lost_eyes = 2
        run.pending = None
        saved = manager.save_game(run.run_id, "lost-eyes-test")
        loaded = manager.load_game(saved["slot"])
        self.assertEqual(loaded.lost_eyes, 2)
        (self.data.root / "saves" / "lost-eyes-test.json").unlink(missing_ok=True)

    def test_event_and_relic_rewards_reach_battle_setup(self) -> None:
        fake = FakeBridge()
        manager = CampaignManager(self.data, bridge_factory=lambda: fake)
        run = manager.start_run(route="UZUMAKI", seed=77)
        manager._apply_event_effects(run, {
            "next_battle_damage": 3,
            "next_battle_draw": 2,
            "tag_damage": {"TAIJUTSU": 2},
            "retain_chakra_cap": 1,
            "speed": 3,
        }, random.Random(0))
        self.assertEqual(run.next_battle_mods["tag_damage"]["ALL"], 3)
        self.assertEqual(run.next_battle_mods["draw"], 2)
        self.assertEqual(run.permanent_tag_damage["TAIJUTSU"], 2)
        self.assertEqual(run.retain_chakra_cap, 1)
        self.assertEqual(run.permanent_speed, 3)
        run.deck.append(CardInstance("B19"))
        manager._apply_event_effects(run, {"discount_form": 1}, random.Random(1))
        self.assertEqual(run.form_cost_deltas["B19"], -1)
        manager._apply_event_effects(run, {"double_next_reward": True, "summon_upgrade": 1},
                                     random.Random(2))
        self.assertTrue(run.flags["double_next_reward"])
        self.assertTrue(run.flags["summon_upgrade"])

        manager._add_relic(run, "R17")
        self.assertEqual(run.max_hp, 125)
        node = run.layers[0][0]
        manager._begin_battle(run, node)
        assert fake.setup is not None
        self.assertEqual(fake.setup["retain_chakra_cap"], 1)
        self.assertEqual(fake.setup["player_speed_bonus"], 3)
        self.assertEqual(fake.setup["card_cost_deltas"]["B19"], -1)
        self.assertIn("R17", run.relics)
        self.assertTrue(any(status[1] == "HEAL_PER_TURN" and status[4] == 5
                            for status in fake.statuses))
        self.assertTrue(any(status[1] == "TAIJUTSU_FLAT" and status[4] == 2
                            for status in fake.statuses))
        self.assertTrue(any(status[1] == "ALL_DAMAGE_FLAT" and status[4] == 3
                            for status in fake.statuses))
        self.assertTrue(any(status[1] == "SUMMON_EXTRA_ACTION"
                            for status in fake.statuses))
        self.assertTrue(any(event.get("kind") == "draw" and event.get("amount") == 2
                            for event in fake.events))

    def test_map_has_twelve_layers_and_boss(self) -> None:
        manager = CampaignManager(self.data, bridge_factory=FakeBridge)
        run = manager.start_run(route="UZUMAKI", seed=42)
        self.assertEqual(len(run.layers), 12)
        self.assertEqual(run.layers[-1][0].kind, "BOSS")
        self.assertTrue(all(2 <= len(layer) <= 3 for layer in run.layers[:-1]))
        self.assertEqual(len(run.layers[-1]), 1)
        self.assertEqual(run.layers[0][0].kind, "COMBAT")
        self.assertIn("COMBAT", NODE_LABELS)

    def test_combat_victory_and_reward(self) -> None:
        fake = FakeBridge()
        manager = CampaignManager(self.data, bridge_factory=lambda: fake)
        run = manager.start_run(route="UZUMAKI", seed=7)
        node = run.layers[0][0]
        manager.choose_node(run.run_id, node.node_id)
        self.assertIsNotNone(fake.setup)
        self.assertEqual(fake.setup["enemy_id"], node.enemy_id)
        coin_before = run.ryo
        fake.last_state["lost_eyes"] = 1
        result = manager.battle_play(run.run_id, "B01")
        self.assertTrue(result["victory"])
        self.assertEqual(run.lost_eyes, 1, "battle lost_eyes is synchronized into the run")
        self.assertTrue(fake.closed)
        self.assertEqual(run.pending["type"], "REWARDS")
        card = run.pending["cards"][0]
        manager.claim_reward(run.run_id, card)
        self.assertGreater(run.ryo, coin_before)
        self.assertEqual(run.layer, 1)
        self.assertIn(card, [item.card_id for item in run.deck])

    def test_rest_camp_and_train(self) -> None:
        manager = CampaignManager(self.data, bridge_factory=FakeBridge)
        run = manager.start_run(route="UZUMAKI", seed=11)
        run.layer = 3
        rest_node = next(node for node in run.layers[3] if node.kind == "REST")
        manager.choose_node(run.run_id, rest_node.node_id)
        run.hp = 50
        manager.rest_action(run.run_id, "CAMP")
        self.assertGreater(run.hp, 50)
        # Move to the next rest and train once.
        run.layer = 10
        rest_node = next(node for node in run.layers[10] if node.kind == "REST")
        manager.choose_node(run.run_id, rest_node.node_id)
        hp = run.max_hp
        manager.rest_action(run.run_id, "TRAIN", choice="HP")
        self.assertEqual(run.max_hp, hp + 10)
        self.assertIn(run.act, run.train_used_acts)

    def test_shop_and_relic(self) -> None:
        manager = CampaignManager(self.data, bridge_factory=FakeBridge)
        run = manager.start_run(route="UZUMAKI", seed=19)
        run.layer = 5
        shop_node = next(node for node in run.layers[5] if node.kind == "SHOP")
        manager.choose_node(run.run_id, shop_node.node_id)
        stock = run.pending["stock"]
        card_item = next(item for item in stock if item["kind"] == "CARD")
        run.ryo = 999
        manager.shop_buy(run.run_id, card_item["id"])
        self.assertIn(card_item["id"], [card.card_id for card in run.deck])
        manager.leave_shop(run.run_id)
        self.assertEqual(run.layer, 6)

    def test_event(self) -> None:
        manager = CampaignManager(self.data, bridge_factory=FakeBridge)
        run = manager.start_run(route="UZUMAKI", seed=23)
        run.layer = 9
        event_node = next(node for node in run.layers[9] if node.kind == "EVENT")
        manager.choose_node(run.run_id, event_node.node_id)
        event = run.pending["event"]
        option = event["options"][0]
        manager.event_action(run.run_id, option["id"])
        self.assertIsNone(run.pending)
        self.assertEqual(run.layer, 10)

    def test_relic_setup_hooks(self) -> None:
        fake = FakeBridge()
        manager = CampaignManager(self.data, bridge_factory=lambda: fake)
        run = manager.start_run(route="UZUMAKI", seed=31)
        manager._add_relic(run, "R01")
        manager._add_relic(run, "R09")
        manager._add_relic(run, "R15")
        manager._add_relic(run, "R16")
        manager._add_relic(run, "R19")
        node = run.layers[0][0]
        manager.choose_node(run.run_id, node.node_id)
        self.assertEqual(fake.setup["summon_slots"], 2)
        self.assertTrue(any(e.get("kind") == "block" and e.get("amount") == 10 for e in fake.events))
        self.assertTrue(any(s[1] == "CLONE_VOLLEY_BONUS" and s[4] == 2 for s in fake.statuses))
        self.assertTrue(any(e.get("kind") == "modifier" and e.get("summon_duration_bonus") == 1
                            for e in fake.events))

    def test_difficulty_two_and_chaos(self) -> None:
        manager = CampaignManager(self.data, bridge_factory=FakeBridge)
        run = manager.start_run(route="UZUMAKI", difficulty=2, seed=37)
        self.assertIn("TOKEN_WANTED", [card.card_id for card in run.deck])
        with self.assertRaises(CampaignError):
            manager.start_run(route="CHAOS", seed=38)
        manager.chaos_unlocked = True
        chaos_run = manager.start_run(route="CHAOS", seed=39)
        self.assertTrue(chaos_run.chaos)
        self.assertEqual(chaos_run.route, "CHAOS")
        pool = self.data.eligible_cards("CHAOS", 4, chaos=True)
        clans = {card["clan"] for card in pool}
        self.assertIn("UZUMAKI", clans)
        self.assertIn("UCHIHA", clans)

    def test_act_progression(self) -> None:
        fake = FakeBridge()
        manager = CampaignManager(self.data, bridge_factory=lambda: fake)
        run = manager.start_run(route="UZUMAKI", seed=43)
        run.layer = 11
        boss = run.layers[-1][0]
        manager.choose_node(run.run_id, boss.node_id)
        manager.battle_play(run.run_id, "B01")
        manager.claim_reward(run.run_id, run.pending["cards"][0])
        self.assertEqual(run.act, 2)
        self.assertEqual(run.layer, 0)
        self.assertEqual(run.base_chakra, 4)
        self.assertEqual(run.hp, run.max_hp)

    def test_save_and_load(self) -> None:
        manager = CampaignManager(self.data, bridge_factory=FakeBridge)
        run = manager.start_run(route="UZUMAKI", seed=59)
        run.ryo = 321
        manager.save_game(run.run_id, "slot-test")
        saves = manager.list_saves()
        self.assertTrue(any(item["slot"] == "slot-test" for item in saves))
        loaded = manager.load_game("slot-test")
        self.assertEqual(loaded.run_id, run.run_id)
        self.assertEqual(loaded.ryo, 321)
        self.assertEqual(len(loaded.layers), 12)
        # cleanup this test save
        (self.data.root / "saves" / "slot-test.json").unlink(missing_ok=True)

    def test_endless_scaling(self) -> None:
        fake = FakeBridge()
        manager = CampaignManager(self.data, bridge_factory=lambda: fake)
        source = manager.start_run(route="UZUMAKI", seed=53)
        source.victory = True
        endless = manager.start_endless(source.run_id)
        self.assertTrue(endless.endless)
        self.assertEqual(endless.endless_floor, 1)
        endless.endless_floor = 2
        node = endless.layers[0][0]
        manager.choose_node(endless.run_id, node.node_id)
        self.assertAlmostEqual(fake.setup["enemy_hp_scale"], 1.15, places=4)
        self.assertAlmostEqual(fake.setup["enemy_damage_scale"], 1.15, places=4)

    def test_true_final_at_difficulty_five(self) -> None:
        fake = FakeBridge()
        manager = CampaignManager(self.data, bridge_factory=lambda: fake)
        run = manager.start_run(route="UZUMAKI", difficulty=5, seed=47)
        run.act = 4
        manager._generate_map(run)
        run.layer = 11
        boss = run.layers[-1][0]
        manager.choose_node(run.run_id, boss.node_id)
        manager.battle_play(run.run_id, "B01")
        manager.claim_reward(run.run_id, run.pending["cards"][0])
        self.assertTrue(run.true_final_done)
        self.assertEqual(run.active_node.node_id, "TRUE_FINAL")
        manager.battle_play(run.run_id, "B01")
        manager.claim_reward(run.run_id, run.pending["cards"][0])
        self.assertTrue(run.victory)
        self.assertTrue(manager.chaos_unlocked)
        (self.data.root / "saves" / f"victory-{run.run_id[:8]}.json").unlink(missing_ok=True)

    def test_boss_difficulty_three_guard(self) -> None:
        fake = FakeBridge()
        manager = CampaignManager(self.data, bridge_factory=lambda: fake)
        run = manager.start_run(route="UZUMAKI", difficulty=3, seed=41)
        run.act = 1
        manager._generate_map(run)
        run.layer = 11
        boss = run.layers[-1][0]
        manager.choose_node(run.run_id, boss.node_id)
        self.assertTrue(any(e.get("kind") == "block" and e.get("amount") == 15 and e.get("target") == "ENEMY"
                            for e in fake.events))
        self.assertTrue(any(s[0] == "ENEMY" and s[1] == "CONTROL_IMMUNITY" for s in fake.statuses))


if __name__ == "__main__":
    unittest.main(verbosity=2)
