"""Reads secrets.ini. Values are taken literally (no quotes, no escaping, no interpolation)."""

import configparser
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SECRETS = ROOT / "secrets.ini"


def load() -> configparser.ConfigParser:
    parser = configparser.ConfigParser(interpolation=None, comment_prefixes=(";",), inline_comment_prefixes=None)
    if not parser.read(SECRETS, encoding="utf-8-sig"):
        raise SystemExit(f"Missing {SECRETS}: copy secrets.ini.example to secrets.ini and fill it in.")
    return parser


def get(section: str, key: str) -> str:
    return load().get(section, key, fallback="").strip()
