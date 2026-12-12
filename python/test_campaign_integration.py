#!/usr/bin/env python3
"""End-to-end campaign -> subprocess C++ engine integration test."""

from __future__ import annotations

import random
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from campaign_manager import CampaignManager, CampaignError  # noqa: E402


class CampaignEngineTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.manager = CampaignManager()
        cls.state = cls.manager.start_run(route="UZUMAKI", seed=123, difficulty=0)

    @classmethod
    def tearDownClass(cls) -> None:
        if cls.state.battle is not None:
            cls.state.battle.close()

    def test_01_enter_combat_and_engine_state(self) -> None:
        node = self.state.layers[0][0]
        result = self.manager.choose_node(self.state.run_id, node.node_id)
        self.assertIn("battle", result)
        state = self.manager.battle_state(self.state.run_id)
        self.assertGreater(state["enemy"]["hp"], 0)
        self.assertEqual(state["turn"], 1)

    def test_02_play_and_end_turn_through_campaign(self) -> None:
        assert self.state.battle is not None
        self.state.battle.add_card("B01", cost_override=0)
        result = self.manager.battle_play(self.state.run_id, "B01")
        self.assertTrue(result["ok"])
        self.assertGreaterEqual(result["damage"], 1)
        end = self.manager.battle_end_turn(self.state.run_id)
        self.assertTrue(end["ok"])

    def test_03_uz01_temporary_kunai_is_zero_cost_and_playable(self) -> None:
        assert self.state.battle is not None
        self.state.battle.add_card("UZ01")
        state = self.manager.battle_state(self.state.run_id)
        uz01_index = next(i for i, card in enumerate(state["hand"]) if card["id"] == "UZ01")
        played = self.manager.battle_play(self.state.run_id, hand_index=uz01_index)
        self.assertTrue(played["ok"])
        state = self.manager.battle_state(self.state.run_id)
        kunai_index = next(i for i, card in enumerate(state["hand"])
                           if card["id"] == "B01" and card["temporary"])
        kunai = state["hand"][kunai_index]
        self.assertEqual(kunai["cost"], 0)
        self.assertEqual(kunai["instance_id"].startswith("I"), True)
        before = state["enemy"]["hp"]
        played = self.manager.battle_play(self.state.run_id, hand_index=kunai_index)
        self.assertTrue(played["ok"])
        after = self.manager.battle_state(self.state.run_id)["enemy"]["hp"]
        self.assertGreater(before, after)

    def test_04_event_rewards_reach_engine(self) -> None:
        manager = CampaignManager()
        run = manager.start_run(route="UZUMAKI", seed=124, difficulty=0)
        manager._apply_event_effects(run, {
            "next_battle_damage": 3,
            "next_battle_draw": 2,
            "tag_damage": {"TAIJUTSU": 2},
            "speed": 3,
        }, random.Random(7))
        node = run.layers[0][0]
        manager._begin_battle(run, node)
        assert run.battle is not None
        try:
            state = manager.battle_state(run.run_id)
            statuses = state["player"]["statuses"]
            self.assertEqual(statuses["ALL_DAMAGE_FLAT"]["value"], 3)
            self.assertEqual(statuses["TAIJUTSU_FLAT"]["value"], 2)
            self.assertEqual(state["player"]["speed"], 3)
            self.assertGreaterEqual(state["hand_size"], 7)
            self.assertEqual(run.next_battle_mods, {})
        finally:
            run.battle.close()

    def test_05_ev12_retain_chakra_in_engine(self) -> None:
        manager = CampaignManager()
        run = manager.start_run(route="UZUMAKI", seed=125, difficulty=0)
        manager._apply_event_effects(run, {"retain_chakra_cap": 1}, random.Random(8))
        node = run.layers[0][0]
        manager._begin_battle(run, node)
        assert run.battle is not None
        try:
            state = manager.battle_state(run.run_id)
            self.assertEqual(state["retain_chakra_cap"], 1)
            self.assertGreaterEqual(state["player"]["chakra"], 3)
            run.battle.end_turn()
            state = manager.battle_state(run.run_id)
            self.assertEqual(state["turn"], 2)
            self.assertEqual(state["player"]["chakra"], 4)
        finally:
            run.battle.close()

    def test_06_r17_relic_reaches_engine(self) -> None:
        manager = CampaignManager()
        run = manager.start_run(route="UZUMAKI", seed=126, difficulty=0)
        manager._add_relic(run, "R17")
        node = run.layers[0][0]
        manager._begin_battle(run, node)
        assert run.battle is not None
        try:
            state = manager.battle_state(run.run_id)
            self.assertEqual(state["player"]["max_hp"], 125)
            self.assertEqual(state["player"]["statuses"]["HEAL_PER_TURN"]["value"], 5)
            self.assertIn("POISON_IMMUNE", state["player"]["statuses"])
        finally:
            run.battle.close()

    def test_07_error_path(self) -> None:
        with self.assertRaises(CampaignError):
            self.manager.choose_node(self.state.run_id, "NOT_A_NODE")


if __name__ == "__main__":
    unittest.main(verbosity=2)
