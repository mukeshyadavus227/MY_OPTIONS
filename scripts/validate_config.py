#!/usr/bin/env python3
"""Validate a ThetaGang TOML config against ThetaGang's own Config model.

This is the same construction ThetaGang does at startup (thetagang.py), so it
catches schema/type/constraint errors (e.g. symbol weights not summing to 1.0)
before anything is deployed.

Usage:
    python scripts/validate_config.py [config/thetagang.toml]

Requires `thetagang` installed (CI installs the version pinned in the
Dockerfile).
"""

from __future__ import annotations

import sys
from pathlib import Path

import tomlkit  # provided as a ThetaGang dependency

from thetagang.config import Config, enabled_stage_ids_from_run


def _mask_account(number: object) -> str:
    """Mask an IBKR account number so it never lands in CI logs in full.

    Keeps only the leading paper/live prefix (``DU`` = paper, ``U`` = live) for
    at-a-glance context, e.g. ``DU0000000`` -> ``DU•••••••``.
    """
    s = str(number)
    prefix = len(s) - len(s.lstrip("DUFI"))
    prefix = min(max(prefix, 1), 2)
    return s[:prefix] + "•" * (len(s) - prefix)


def main() -> int:
    path = Path(sys.argv[1] if len(sys.argv) > 1 else "config/thetagang.toml")
    try:
        doc = tomlkit.parse(path.read_text()).unwrap()
        cfg = Config(**doc)
    except FileNotFoundError:
        print(f"ERROR: config not found: {path}", file=sys.stderr)
        return 1
    except Exception as exc:  # noqa: BLE001 - surface any validation error cleanly
        print(f"ERROR: invalid config {path}: {exc}", file=sys.stderr)
        return 1

    print(f"OK: {path} is a valid ThetaGang config")
    print(f"  account:  {_mask_account(cfg.runtime.account.number)}")
    print(f"  watchdog: {cfg.runtime.watchdog.host}:{cfg.runtime.watchdog.port}")
    print(f"  symbols:  {list(cfg.portfolio.symbols.keys())}")
    print(f"  stages:   {enabled_stage_ids_from_run(cfg.run)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
