"""Load the shared YAML config used by the simulator, bridge and dev broker."""
from __future__ import annotations

import argparse
from pathlib import Path
from typing import Any

import yaml

TOOLS_DIR = Path(__file__).resolve().parent.parent
DEFAULT_CONFIG = TOOLS_DIR / "config.yaml"


class Config(dict):
    """A dict with the folder of the config file, so relative paths resolve next to it."""

    base_dir: Path = TOOLS_DIR

    def resolve_path(self, value: str) -> Path:
        path = Path(value)
        return path if path.is_absolute() else (self.base_dir / path).resolve()


def load_config(path: str | Path | None = None) -> Config:
    config_path = Path(path) if path else DEFAULT_CONFIG
    with config_path.open("r", encoding="utf-8") as f:
        data: dict[str, Any] = yaml.safe_load(f) or {}
    cfg = Config(data)
    cfg.base_dir = config_path.resolve().parent
    return cfg


def config_from_cli(description: str) -> tuple[Config, argparse.Namespace]:
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument("--config", default=None, help="Path to config.yaml (default: Tools/config.yaml)")
    args = parser.parse_args()
    return load_config(args.config), args
