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

## Quickstart (paper)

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

1. `.env`: `TRADING_MODE=live`, confirm `READ_ONLY_API=no`.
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
