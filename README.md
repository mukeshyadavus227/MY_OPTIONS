# my_options — ThetaGang + IB Gateway (split deployment)

A thin, self-contained deployment that runs the **unmodified upstream
[ThetaGang](https://github.com/brndnmtthws/thetagang)** options bot against the
lightweight **[gnzsnz IB Gateway](https://github.com/gnzsnz/ib-gateway-docker)**
container — instead of ThetaGang's heavier bundled-TWS image.

This is **orchestration only**: no ThetaGang or gateway source is forked,
copied, or modified, so there are no AGPL derivative obligations and no parallel
codebase to maintain. ThetaGang's built-in `--without-ibc` flag does all the
work — it tells the bot to connect to a gateway you already run rather than
launching its own.

> **New to this? Follow the [VPS setup runbook](docs/SETUP.md)** — a step-by-step
> from a fresh server to paper trading to live, including the IBKR secondary-user
> / MFA workaround and a troubleshooting table.
>
> **Want to understand the strategy first?** See
> [How ThetaGang Works (plain English)](docs/STRATEGY.md) — what it trades, entry
> timing, DTE/delta/strikes, profit-taking, risk controls, strengths & weaknesses.
>
> **Brand new to all of this?** Read the
> [Plain-English User Manual](docs/USER_MANUAL.md) — a friendly, jargon-free
> overview of what this repo is and how you'd use it.

## Why this layout

| | Bundled ThetaGang image | This split deployment |
|---|---|---|
| Broker app | Full **TWS** (heavy) | Lightweight **IB Gateway** |
| Gateway lifecycle | Relaunched every run | Long-running, auto-relogin |
| Gateway updates | When the bot author bumps | Independent (`IB_GATEWAY_TAG`) |
| Extras | — | VNC, 2FA recovery, read-only-API safety |
| ThetaGang code | unchanged | **unchanged** |

## Architecture

```
docker compose project "algo-trader"  (internal network)

  ib-gateway   gnzsnz IB Gateway, restart: always
     └─ login via TWS_USERID/TWS_PASSWORD; API on the network:
        paper -> ib-gateway:4004   live -> ib-gateway:4003   (VNC: localhost:5900)

  thetagang    slim pip image, idle sidecar
     └─ Ofelia execs `thetagang --without-ibc ...` on schedule -> connects to ib-gateway

  scheduler    Ofelia, fires the daily run from the thetagang container's labels
```

## VPS requirements

The sizing driver is **IB Gateway** — a Java/Swing app running headless under
Xvfb, up 24/7. ThetaGang itself is a short daily process; Ofelia is negligible.

| Resource | Minimum | Recommended | Notes |
|---|---|---|---|
| vCPU | 1 | **2** | Gateway is mostly idle; headroom for the daily run + JVM GC. |
| RAM | 2 GB | **4 GB** | Gateway/JVM ~0.8–1.5 GB resident + Xvfb/bot/OS. 2 GB is tight (OOM risk on chain scans); use 4 GB if running many symbols or `TRADING_MODE=both`. |
| Disk | 15 GB | **25–40 GB SSD** | Images dominate (gateway ~1.5–2 GB, slim bot ~0.2 GB) + Docker overhead, logs, sqlite DB. SSD preferred. |
| Swap | — | **2 GB** | Insurance against transient JVM spikes on small boxes. |
| Arch | — | **x86-64** | gnzsnz has experimental aarch64 (Pi/ARM); x86-64 is the proven path. |

**Sweet spot:** 2 vCPU / 4 GB / 40 GB SSD (e.g. Hetzner CX22, DigitalOcean
Basic, Vultr/Linode 4 GB, AWS t3.small/medium). **Floor:** 1 vCPU / 2 GB / 20 GB
for paper / light use.

**Software:** 64-bit Linux (Ubuntu 22.04/24.04 LTS), **Docker Engine + Compose
v2**. Set the host timezone and `TIME_ZONE` in `.env` to match your schedule —
the Ofelia cron and exchange-hours logic are time-sensitive.

**Operational must-haves (these bite more than hardware):**
- **Always-on** at your scheduled run time (gateway runs 24/7; bot fires daily).
- **Static IP** — IBKR's secondary-account IP restriction (the MFA workaround)
  assumes a stable IP.
- **Locked-down networking** — expose **only SSH**. Do **not** publish the API
  port (4003/4004) or VNC (5900) to the internet. The compose file keeps the API
  internal and binds VNC to `127.0.0.1`; reach VNC via an SSH tunnel.
- **Backups** — snapshot the volume, or at least `./data/thetagang.db` and
  `./tws_settings`, to keep trade history and avoid redoing gateway login.

> Sizing scales with **symbol count × `api_response_wait_time`** (option-chain
> scans), i.e. more RAM/time — not more cores. Running live + paper together
> roughly doubles the gateway footprint.

## Quickstart (paper)

> **First-run safe defaults.** `.env.example` ships `TRADING_MODE=paper` and
> `READ_ONLY_API=yes`, so your first bring-up **cannot place an order**. If you
> don't have real-time IBKR market data, also set `market_data_type = 3`
> (delayed) in `config/thetagang.toml`. Flip `READ_ONLY_API=no` (and
> `market_data_type` back to `1`) only after the dry run looks right.

```bash
cp .env.example .env          # then edit: TWS_USERID / TWS_PASSWORD
                              # edit config/thetagang.toml: account.number + symbols
docker compose build

# 1) Start the gateway and wait until it reports healthy (logged in)
docker compose up -d ib-gateway
docker compose ps            # wait for ib-gateway = healthy
                             # (optional) set VNC_SERVER_PASSWORD and view localhost:5900

# 2) Dry run — proves connectivity + config, places NO trades
docker compose run --rm --entrypoint thetagang thetagang \
    --without-ibc --config /etc/thetagang/thetagang.toml --dry-run
#   Expect: Account Summary + Portfolio tables, a list of proposed orders, exit 0.

# 3) Start the idle bot sidecar + scheduler for the daily cadence
docker compose up -d thetagang scheduler
docker compose logs -f scheduler     # confirm the job is scheduled
```

Trigger an on-demand real run any time:

```bash
docker compose exec thetagang thetagang --without-ibc --config /etc/thetagang/thetagang.toml
```

## Configuration

- **`.env`** — gateway credentials, `TRADING_MODE`, `SCHEDULE`, `TIME_ZONE`,
  `READ_ONLY_API`, `IB_GATEWAY_TAG`, VNC. (See `.env.example`.)
- **`config/thetagang.toml`** — all ThetaGang behavior (symbols, weights, wheel
  parameters). Edit `[runtime.account].number` and `[portfolio.symbols]` first.
- **`SCHEDULE`** — Ofelia 6-field cron (with seconds). Default `0 0 10 * * 1-5`
  = 10:00 local, Mon–Fri.

## Going live (after you've validated on paper)

1. `.env`: `TRADING_MODE=live`, `API_PORT=4003`, confirm `READ_ONLY_API=no`.
2. `config/thetagang.toml`: `[runtime.watchdog].port = 4003`, and set the **live**
   `[runtime.account].number` (starts with `U`).
3. `docker compose up -d --force-recreate ib-gateway && docker compose restart thetagang scheduler`.

> ⚠️ Options trading carries substantial, potentially unlimited risk. Validate
> thoroughly on a paper account first. You are responsible for every trade this
> places.

## Bumping versions

- **Gateway:** change `IB_GATEWAY_TAG` in `.env` (e.g. `stable`/`latest`/a pinned
  version), then `docker compose pull ib-gateway && docker compose up -d ib-gateway`.
- **ThetaGang:** bump `THETAGANG_VERSION` (build arg in `thetagang/Dockerfile`),
  then `docker compose build thetagang && docker compose up -d thetagang`.

## Monitoring & alerts

ThetaGang has no built-in alerting, so the scheduled run is wrapped by
`thetagang/notify.py`, which **sends a Telegram message on failure** (and,
optionally, on success). Configure it in `.env`:

```
TELEGRAM_BOT_TOKEN=...   # from @BotFather
TELEGRAM_CHAT_ID=...     # from @userinfobot
NOTIFY_ON_SUCCESS=       # 1/true/yes to also alert on success
```

Leave the token/chat blank to disable — the wrapper then just runs the bot. It
always streams output to `docker compose logs` and exits with the bot's real
exit code, so other monitoring keeps working. Also observe via:
- the SQLite state DB under `./data/thetagang.db` (runs, executions, snapshots),
- the gateway VNC GUI for login/session issues,
- Ofelia logs for scheduled-run status.

## CI

`.github/workflows/lint.yml` runs on push/PR:
- **hadolint** on the Dockerfile,
- `docker compose config` validation,
- `config/thetagang.toml` parsed **and** constructed against ThetaGang's own
  `Config` model (using the version pinned in the Dockerfile) — this catches
  config mistakes (like weights not summing to 1.0) before deploy.
