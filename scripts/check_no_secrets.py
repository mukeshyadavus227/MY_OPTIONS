#!/usr/bin/env python3
"""Fail if any git-tracked file contains a secret or IBKR account number.

This enforces the deployment's hard rule: **no broker credentials, IBKR account
numbers, or account data ever land in version control.** Only the placeholder
shipped in ``config/thetagang.toml`` is allowed; your real account number stays
in your local (untracked) copy, and credentials live only in ``.env`` (which is
gitignored).

Runs in CI (see ``.github/workflows/lint.yml``); also runnable locally or as a
pre-commit hook, from the repo root:

    python scripts/check_no_secrets.py

It only inspects files git is tracking, so anything ``.gitignore`` excludes
(``.env``, ``data/*.db``, logs) is never even read. Any match is **masked** in
the output so this check can't itself leak a secret into the CI log.
"""

from __future__ import annotations

import re
import subprocess
import sys

# This guard and the security doc necessarily contain the patterns/examples
# below, so they are not scanned for matches.
_SKIP_FILES = {
    "scripts/check_no_secrets.py",
    "SECURITY.md",
}

# Binary/large files we never need to scan (none should be tracked, but be safe).
_SKIP_SUFFIXES = (".db", ".sqlite", ".sqlite3", ".png", ".jpg", ".jpeg", ".jar")
_MAX_BYTES = 1_000_000

# Intentionally-committed placeholders that must NOT trip the guard.
_ALLOWED = {"DU0000000"}

# (label, pattern). A match outside _ALLOWED fails the build.
_PATTERNS: list[tuple[str, re.Pattern[str]]] = [
    # IBKR account numbers: live "U" + 7 digits, paper "DU" + 7, advisor "DF"/"DI".
    ("IBKR account number", re.compile(r"\b(?:D[UFI]|U)\d{7}\b")),
    # Telegram bot token: "<8-10 digits>:<35 url-safe base64 chars>".
    ("Telegram bot token", re.compile(r"\b\d{8,10}:[A-Za-z0-9_-]{35}\b")),
]


def _mask(token: str) -> str:
    """Reveal only the first 2 chars; never echo a full secret to the log."""
    if len(token) <= 2:
        return "*" * len(token)
    return token[:2] + "*" * (len(token) - 2)


def _tracked_files() -> list[str]:
    out = subprocess.run(
        ["git", "ls-files"], check=True, capture_output=True, text=True
    ).stdout
    return [
        p
        for p in out.splitlines()
        if p and p not in _SKIP_FILES and not p.endswith(_SKIP_SUFFIXES)
    ]


def main() -> int:
    findings: list[str] = []
    for path in _tracked_files():
        try:
            with open(path, "rb") as fh:
                raw = fh.read(_MAX_BYTES + 1)
        except OSError:
            continue
        if len(raw) > _MAX_BYTES:
            continue  # unexpectedly large; skip rather than scan a blob
        text = raw.decode("utf-8", errors="ignore")
        for lineno, line in enumerate(text.splitlines(), 1):
            for label, pattern in _PATTERNS:
                for match in pattern.finditer(line):
                    token = match.group(0)
                    if token in _ALLOWED:
                        continue
                    findings.append(f"{path}:{lineno}: {label} -> {_mask(token)}")

    if findings:
        print("SECRET GUARD FAILED — tracked files contain secrets/account data:")
        for finding in findings:
            print(f"  {finding}")
        print(
            "\nThese must not be committed. Move credentials to .env (gitignored) "
            "and keep your real account number in your local config only.\n"
            "If a match is a genuine placeholder, add it to _ALLOWED in this script."
        )
        return 1

    print("secret-guard OK: no IBKR account numbers or credentials in tracked files.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
