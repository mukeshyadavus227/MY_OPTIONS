# Security & data handling

This deployment is built so that **no IBKR account number, broker credential, or
account/position data ever lands in version control or is exchanged between this
repo and the ThetaGang code it runs.** This file documents how that guarantee is
enforced and what you must (and must not) do.

## What never goes in git

| Sensitive data | Where it lives | Kept out of git by |
|---|---|---|
| IBKR username / password | `.env` (the gateway owns login) | `.gitignore` (`.env`, `.env.*`) |
| Telegram / VNC secrets | `.env` | `.gitignore` |
| Your **real** IBKR account number | your local `config/thetagang.toml` | only the placeholder `DU0000000` is committed; the CI guard blocks real ones |
| Positions, trades, P&L, account value | `data/thetagang.db`, `data/*.log` | `.gitignore` (`data/*`, `*.db`, `*.log`) |

The committed `config/thetagang.toml` ships a **placeholder** account number.
Put your real one in your local copy only — never commit it.

## No data path to the ThetaGang fork

The bot is installed from **PyPI** (`pip install thetagang==…`, see
`thetagang/Dockerfile`), not from any fork or source checkout. Nothing — code or
data — is exchanged between this deployment repo and the upstream/forked
ThetaGang source.

## Enforcement (CI)

`scripts/check_no_secrets.py` runs in CI (`.github/workflows/lint.yml`) and
**fails the build** if any git-tracked file contains an IBKR account number or a
Telegram bot token. It reads only the files git tracks (so `.gitignore`d secrets
are never scanned) and **masks** any match in its output, so the check itself
can't leak. `scripts/validate_config.py` likewise masks the account number it
prints (e.g. `DU•••••••`).

Run it locally before committing, from the repo root:

```bash
python scripts/check_no_secrets.py
```

## The one off-box egress: Telegram (optional)

If you set `TELEGRAM_BOT_TOKEN` / `TELEGRAM_CHAT_ID`, `thetagang/notify.py` sends
run alerts to Telegram. Those alerts are **redacted**: IBKR account numbers and
dollar amounts are stripped, and a *successful* run's account/portfolio dump is
never attached (only a status line). On *failure* a redacted error tail is sent
so you can still diagnose. The full, unredacted output always remains in the
local container logs (`docker compose logs thetagang`). Leave the token/chat
blank to disable Telegram entirely.

## If the guard ever fails

Move the offending value out of the tracked file: credentials → `.env`; account
number → your local `config/thetagang.toml` only. If a flagged value is a true
placeholder, add it to `_ALLOWED` in `scripts/check_no_secrets.py`.
