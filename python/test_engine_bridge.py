#!/usr/bin/env python3
"""Subprocess integration test for the JSON-lines C++ engine CLI."""

from __future__ import annotations

import os
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from engine_bridge import EngineBridge  # noqa: E402


class EngineBridgeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.bridge = EngineBridge()
        cls.bridge.start_battle(
            enemy_id="M1_01",
            player_max_hp=300,
            player_starting_chakra=9,
            chakra_per_turn=3,
            opening_hand=0,
            draw_per_turn=0,
            deck=["B01", "B02", "B03", "UZ49", "UZ52"],
            seed=7,
        )

    @classmethod
    def tearDownClass(cls) -> None:
        cls.bridge.close()

    def test_01_state(self) -> None:
        state = self.bridge.state()
        self.assertEqual(state["turn"], 1)
        self.assertEqual(state["enemy"]["name"], "波之国浪人武士")
        self.assertEqual(state["enemy_ai"]["id"], "M1_01")
        self.assertEqual(state["enemy_ai"]["intent"], "乱刀斩")

    def test_02_card_play(self) -> None:
        self.assertTrue(self.bridge.add_card("B01")["ok"])
        result = self.bridge.play("B01")
        self.assertTrue(result["ok"])
        self.assertEqual(result["damage"], 6)
        self.assertEqual(result["cost_paid"], 1)
        state = result["state"]
        self.assertEqual(state["enemy"]["hp"], 34)

    def test_03_hiraishin_mark(self) -> None:
        self.assertTrue(
            self.bridge.add_status("HIRAISHIN_MARK", stacks=2, target="ENEMY")["ok"]
        )
        self.assertTrue(self.bridge.add_card("UZ52")["ok"])
        result = self.bridge.play("UZ52")
        self.assertTrue(result["ok"])
        self.assertEqual(result["damage"], 26)

    def test_04_end_turn(self) -> None:
        result = self.bridge.end_turn()
        self.assertTrue(result["ok"])
        self.assertEqual(result["state"]["turn"], 2)
        self.assertGreaterEqual(result["enemy_damage"], 0)

    def test_05_enemy_ai_sequence(self) -> None:
        state = self.bridge.state()
        self.assertIn(state["enemy_ai"]["last_skill"], {"乱刀斩", "架刀防御"})

    def test_06_boss_state(self) -> None:
        self.bridge.start_battle(
            enemy_id="BOSS3_UZ",
            player_max_hp=1000,
            opening_hand=0,
            draw_per_turn=0,
            deck=["B01"],
            seed=11,
        )
        state = self.bridge.state()
        self.assertEqual(state["enemy_ai"]["stage"], "修罗 + 饿鬼")
        self.assertEqual(state["enemy"]["max_hp"], 160)

    def test_07_error_is_json(self) -> None:
        result = self.bridge.play("NOT_A_CARD")
        self.assertFalse(result["ok"])
        self.assertIn("not in hand", result["error"])


if __name__ == "__main__":
    unittest.main(verbosity=2)
