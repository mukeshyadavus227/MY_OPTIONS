#!/usr/bin/env python3
"""Run ThetaGang and send a Telegram alert on the result.

Usage (this is what the scheduler invokes):
    python /opt/notify.py thetagang --without-ibc --config /etc/thetagang/thetagang.toml

Behavior:
  - Runs the given command, streams its output to this process's stdout
    (so `docker compose logs` still shows everything).
  - On failure (non-zero exit) — or always, if NOTIFY_ON_SUCCESS is truthy —
    posts a short message to Telegram with the exit code and the output tail.
  - Exits with the wrapped command's exit code (so cron/monitoring still see it).

Telegram is OPTIONAL: if TELEGRAM_BOT_TOKEN / TELEGRAM_CHAT_ID are unset, the
wrapper just runs the command and logs that notifications are disabled.

Env:
  TELEGRAM_BOT_TOKEN   Bot token from @BotFather
  TELEGRAM_CHAT_ID     Target chat id
  NOTIFY_ON_SUCCESS    "1"/"true"/"yes" to also notify on success (default: off)
"""

from __future__ import annotations

import json
import os
import socket
import subprocess
import sys
import urllib.error
import urllib.request
from datetime import datetime, timezone

# Telegram messages cap at 4096 chars; leave headroom for our header.
_MAX_OUTPUT_TAIL = 3000
_TRUTHY = {"1", "true", "yes", "on"}


def _send_telegram(text: str) -> None:
    token = os.environ.get("TELEGRAM_BOT_TOKEN", "").strip()
    chat_id = os.environ.get("TELEGRAM_CHAT_ID", "").strip()
    if not token or not chat_id:
        print("notify: TELEGRAM_BOT_TOKEN/TELEGRAM_CHAT_ID unset; skipping alert.")
        return

    url = f"https://api.telegram.org/bot{token}/sendMessage"
    payload = json.dumps(
        {"chat_id": chat_id, "text": text, "disable_web_page_preview": True}
    ).encode()
    req = urllib.request.Request(
        url, data=payload, headers={"Content-Type": "application/json"}
    )
    try:
        with urllib.request.urlopen(req, timeout=15) as resp:
            resp.read()
        print("notify: Telegram alert sent.")
    except (urllib.error.URLError, OSError) as exc:
        # Never let a notification failure mask the run's real exit code.
        print(f"notify: failed to send Telegram alert: {exc}", file=sys.stderr)


def main() -> int:
    cmd = sys.argv[1:]
    if not cmd:
        print("notify: no command provided", file=sys.stderr)
        return 2

    host = socket.gethostname()
    started = datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%M:%SZ")

    # Capture combined output while still echoing it to our stdout.
    proc = subprocess.run(
        cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    output = proc.stdout or ""
    sys.stdout.write(output)
    sys.stdout.flush()

    code = proc.returncode
    notify_on_success = (
        os.environ.get("NOTIFY_ON_SUCCESS", "").strip().lower() in _TRUTHY
    )

    if code != 0 or notify_on_success:
        status = "✅ SUCCESS" if code == 0 else f"❌ FAILED (exit {code})"
        tail = output[-_MAX_OUTPUT_TAIL:] if output else "(no output)"
        message = (
            f"ThetaGang run {status}\n"
            f"host: {host}\n"
            f"started: {started}\n"
            f"cmd: {' '.join(cmd)}\n"
            f"--- output tail ---\n{tail}"
        )
        _send_telegram(message)

    return code


if __name__ == "__main__":
    sys.exit(main())
