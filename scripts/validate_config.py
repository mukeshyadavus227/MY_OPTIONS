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

import tomlkit  # provided as a ThetaGang dependency

from thetagang.config import Config, enabled_stage_ids_from_run


def main() -> int:
    path = sys.argv[1] if len(sys.argv) > 1 else "config/thetagang.toml"
    raw = open(path).read()
    doc = tomlkit.parse(raw).unwrap()
    cfg = Config(**doc)
    print(f"OK: {path} is a valid ThetaGang config")
    print(f"  account:  {cfg.runtime.account.number}")
    print(f"  watchdog: {cfg.runtime.watchdog.host}:{cfg.runtime.watchdog.port}")
    print(f"  symbols:  {list(cfg.portfolio.symbols.keys())}")
    print(f"  stages:   {enabled_stage_ids_from_run(cfg.run)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
