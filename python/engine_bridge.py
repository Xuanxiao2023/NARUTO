"""Line-delimited JSON bridge to the compiled C++ battle CLI.

Python never imports a pybind11 module here. This keeps a MinGW-built engine and
an MSVC-built CPython ABI-separated: only UTF-8 JSON crosses the process
boundary.
"""

from __future__ import annotations

import json
import os
import subprocess
import threading
from pathlib import Path
from typing import Any, Mapping

PROJECT_ROOT = Path(__file__).resolve().parents[1]


class EngineError(RuntimeError):
    pass


def _candidate_cli_paths() -> list[Path]:
    names = ["naruto_cli.exe", "naruto_cli"]
    folders = [
        PROJECT_ROOT / "build" / "python",
        PROJECT_ROOT / "build",
        PROJECT_ROOT / "build" / "Release",
        PROJECT_ROOT / "build" / "Debug",
        PROJECT_ROOT / ".tmp_build",
    ]
    result: list[Path] = []
    for folder in folders:
        for name in names:
            result.append(folder / name)
    return result


def find_cli(explicit: str | Path | None = None) -> Path:
    if explicit:
        path = Path(explicit)
        if path.is_file():
            return path
        raise FileNotFoundError(f"naruto_cli not found: {path}")
    env_path = os.environ.get("NARUTO_CLI")
    if env_path:
        path = Path(env_path)
        if path.is_file():
            return path
        raise FileNotFoundError(f"NARUTO_CLI points to a missing file: {path}")
    for candidate in _candidate_cli_paths():
        if candidate.is_file():
            return candidate
    raise FileNotFoundError(
        "naruto_cli binary not found. Build it with CMake or set NARUTO_CLI."
    )


class EngineBridge:
    """Persistent subprocess speaking one JSON object per line."""

    def __init__(
        self,
        cli_path: str | Path | None = None,
        cards_path: str | Path | None = None,
        enemies_path: str | Path | None = None,
        tokens_path: str | Path | None = None,
        timeout: float = 20.0,
    ) -> None:
        self.cli_path = find_cli(cli_path)
        self.cards_path = Path(
            cards_path or os.environ.get("NARUTO_CARDS") or PROJECT_ROOT / "data" / "cards.json"
        )
        self.enemies_path = Path(
            enemies_path
            or os.environ.get("NARUTO_ENEMIES")
            or PROJECT_ROOT / "data" / "enemies.json"
        )
        if not self.cards_path.is_file():
            raise FileNotFoundError(f"cards.json not found: {self.cards_path}")
        if not self.enemies_path.is_file():
            raise FileNotFoundError(f"enemies.json not found: {self.enemies_path}")
        self.tokens_path = Path(
            tokens_path or os.environ.get("NARUTO_TOKENS") or PROJECT_ROOT / "data" / "tokens.json"
        )
        self.timeout = timeout
        self._lock = threading.Lock()
        self._process: subprocess.Popen[str] | None = None
        self._start_process()

    def _start_process(self) -> None:
        self._process = subprocess.Popen(
            [
                str(self.cli_path),
                "--cards",
                str(self.cards_path),
                "--enemies",
                str(self.enemies_path),
                "--tokens",
                str(self.tokens_path),
            ],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            encoding="utf-8",
            bufsize=1,
        )
        response = self.request({"cmd": "ping"})
        if not response.get("ok"):
            raise EngineError(f"engine failed ping: {response}")

    @property
    def process(self) -> subprocess.Popen[str]:
        if self._process is None or self._process.poll() is not None:
            raise EngineError("engine subprocess is not running")
        return self._process

    def request(self, payload: Mapping[str, Any]) -> dict[str, Any]:
        with self._lock:
            process = self.process
            assert process.stdin is not None and process.stdout is not None
            line = json.dumps(payload, ensure_ascii=False, separators=(",", ":"))
            try:
                process.stdin.write(line + "\n")
                process.stdin.flush()
                response_line = process.stdout.readline()
            except (BrokenPipeError, OSError) as error:
                raise EngineError(f"engine pipe failed: {error}") from error
            if not response_line:
                stderr = ""
                if process.stderr is not None:
                    stderr = process.stderr.read()
                raise EngineError(f"engine exited without a response. stderr={stderr!r}")
            try:
                response = json.loads(response_line)
            except json.JSONDecodeError as error:
                raise EngineError(f"invalid engine response: {response_line!r}") from error
            if not isinstance(response, dict):
                raise EngineError(f"engine response is not an object: {response!r}")
            return response

    def ping(self) -> dict[str, Any]:
        return self.request({"cmd": "ping"})

    def start_battle(self, **setup: Any) -> dict[str, Any]:
        payload = {"cmd": "start", **setup}
        response = self.request(payload)
        if not response.get("ok"):
            raise EngineError(response.get("error", "start failed"))
        return response

    def state(self) -> dict[str, Any]:
        response = self.request({"cmd": "state"})
        if not response.get("ok"):
            raise EngineError(response.get("error", "state failed"))
        return response["state"]

    def play(
        self,
        card_id: str = "",
        target: str = "ENEMY",
        upgraded: bool = False,
        hand_index: int | None = None,
        instance_id: str | None = None,
    ) -> dict[str, Any]:
        payload: dict[str, Any] = {"cmd": "play", "card_id": card_id, "target": target, "upgraded": upgraded}
        if hand_index is not None:
            payload["hand_index"] = hand_index
        if instance_id:
            payload["instance_id"] = instance_id
        return self.request(payload)

    def end_turn(self) -> dict[str, Any]:
        return self.request({"cmd": "end_turn"})

    def enemy_attack(self, amount: int, hits: int = 1, **kwargs: Any) -> dict[str, Any]:
        return self.request({"cmd": "enemy_attack", "amount": amount, "hits": hits, **kwargs})

    def add_card(self, card_id: str, cost_override: int = -1, temporary: bool = False) -> dict[str, Any]:
        return self.request(
            {
                "cmd": "add_card",
                "card_id": card_id,
                "cost_override": cost_override,
                "temporary": temporary,
            }
        )

    def add_status(
        self,
        key: str,
        stacks: int = 1,
        duration: int = 0,
        value: int = 0,
        target: str = "PLAYER",
        debuff: bool = True,
    ) -> dict[str, Any]:
        return self.request(
            {
                "cmd": "add_status",
                "target": target,
                "key": key,
                "stacks": stacks,
                "duration": duration,
                "value": value,
                "debuff": debuff,
            }
        )

    def gain_block(self, amount: int, target: str = "PLAYER") -> dict[str, Any]:
        return self.request({"cmd": "gain_block", "target": target, "amount": amount})

    def draw(self, amount: int = 1) -> dict[str, Any]:
        return self.request({"cmd": "draw", "amount": amount})

    def use_scroll(self, card_id: str) -> dict[str, Any]:
        return self.request({"cmd": "use_scroll", "card_id": card_id})

    def modifier(self, **values: Any) -> dict[str, Any]:
        return self.request({"cmd": "modifier", **values})

    def close(self) -> None:
        if self._process is None:
            return
        process = self._process
        try:
            if process.poll() is None:
                self.request({"cmd": "quit"})
        except Exception:
            pass
        finally:
            try:
                process.terminate()
                process.wait(timeout=2)
            except Exception:
                process.kill()
            for stream in (process.stdin, process.stdout, process.stderr):
                if stream is not None:
                    try:
                        stream.close()
                    except Exception:
                        pass
            self._process = None

    def __enter__(self) -> "EngineBridge":
        return self

    def __exit__(self, *_: Any) -> None:
        self.close()

    def __del__(self) -> None:
        try:
            self.close()
        except Exception:
            pass
