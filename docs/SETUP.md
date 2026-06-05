# Setup Runbook — ThetaGang + IB Gateway on a VPS

A follow-along guide to take this deployment from nothing to a paper-trading
ThetaGang on a fresh VPS, then to live. Work top to bottom; don't skip the
secondary-account step — it's the most common thing that breaks headless setups.

Companion to the top-level [`README.md`](../README.md) (architecture, file
layout, VPS sizing). This doc is the step-by-step.

---

## 0. Before you start — what you need

- An **Interactive Brokers** account with market-data subscriptions for the
  symbols you'll trade (and, ideally, a **paper** account to test against).
- A **VPS**: 2 vCPU / 4 GB / 40 GB SSD, x86-64, Ubuntu 24.04 LTS, **static IP**.
  (See README "VPS requirements". 1 vCPU / 2 GB is the floor for paper.)
- A way to SSH to the VPS.
- ~30–45 minutes.

---

## 1. Create a dedicated IBKR API user (do this first)

IBKR forces **two-factor auth (MFA)** on the primary account user. MFA can't be
answered by a headless gateway, so logins hang or drop. The standard fix is a
**second, limited-permission user** with MFA left disabled and an IP restriction.

1. Log into IBKR **Client Portal** with your primary user.
2. Create a **secondary username** (Settings → Users & Access Rights → add user).
3. Grant it **trading + market data only**. **Remove**: funding/withdrawals,
   transfers, client/account management, configuration changes.
4. Add an **IP restriction** locking the user to your **VPS's static IP**.
5. When you log into the secondary user the first time, **ignore the MFA prompts
   — do NOT enable MFA** for it.
6. Confirm it can reach the **paper** account (you'll use paper first).

> Reference: ThetaGang README FAQ and the IBeam secondary-account guide
> (https://github.com/Voyz/ibeam/wiki/Runtime-environment#using-a-secondary-account).

You now have a `userid` / `password` the gateway can log in with unattended.

---

## 2. Prepare the VPS

SSH in as a sudo user, then:

```bash
# System update
sudo apt-get update && sudo apt-get -y upgrade

# Docker Engine + Compose v2 (official convenience script)
curl -fsSL https://get.docker.com | sudo sh
sudo usermod -aG docker "$USER"      # run docker without sudo
newgrp docker                        # apply group now (or log out/in)
docker version && docker compose version

# Match your trading timezone (used by cron + exchange-hours logic)
sudo timedatectl set-timezone America/New_York

# (Recommended on a 2 GB box) add 2 GB swap
sudo fallocate -l 2G /swapfile && sudo chmod 600 /swapfile
sudo mkswap /swapfile && sudo swapon /swapfile
echo '/swapfile none swap sw 0 0' | sudo tee -a /etc/fstab
```

### Firewall — expose only SSH

The gateway API (4003/4004) and VNC (5900) must **never** be public. The compose
file already keeps the API on the internal Docker network and binds VNC to
`127.0.0.1`, but lock the host down too:

```bash
sudo ufw default deny incoming
sudo ufw default allow outgoing
sudo ufw allow OpenSSH
sudo ufw enable
sudo ufw status
```

---

## 3. Get the deployment onto the VPS

```bash
git clone https://github.com/mukeshyadavus227/MY_OPTIONS.git
cd MY_OPTIONS
# (use the branch/PR you want, e.g.)
# git checkout claude/theragang-repo-review-DW4D6
```

---

## 4. Configure

### 4a. Secrets and toggles — `.env`

```bash
cp .env.example .env
nano .env
```

Set at minimum:

```
TWS_USERID=<your secondary username>
TWS_PASSWORD=<its password>
TRADING_MODE=paper
TIME_ZONE=America/New_York
VNC_SERVER_PASSWORD=<pick one>      # enables VNC for troubleshooting (localhost only)
READ_ONLY_API=yes                   # SAFETY: blocks order placement for the first test
```

> **First-run safe profile.** Those values (`TRADING_MODE=paper` +
> `READ_ONLY_API=yes`) are exactly what `.env.example` ships, so your first
> bring-up **cannot place an order**. You relax `READ_ONLY_API` in §7, only
> after the dry run looks right.

Optional Telegram alerts (failure notifications):

```
TELEGRAM_BOT_TOKEN=<from @BotFather>
TELEGRAM_CHAT_ID=<from @userinfobot>
NOTIFY_ON_SUCCESS=                  # set to 1 to also alert on success
```

### 4b. Trading config — `config/thetagang.toml`

```bash
nano config/thetagang.toml
```

Edit:
- `[runtime.account].number` → your **paper** account (starts with `DU`).
- `[portfolio.symbols]` → your symbols and weights (**weights must sum to 1.0** —
  CI enforces this).
- `[runtime.account].market_data_type` → if you **don't** have real-time IBKR
  market-data subscriptions, set this to `3` (delayed) for now, or the dry run
  shows empty/zero quotes. Switch back to `1` once your data is live.
- Leave `[runtime.watchdog].host = "ib-gateway"`, `port = 4004` (paper).

---

## 5. Build and bring up the gateway

```bash
docker compose build
docker compose up -d ib-gateway

# Watch it log in. Healthy = the API port is up.
docker compose ps                 # wait until ib-gateway shows "healthy"
docker compose logs -f ib-gateway # Ctrl-C once you see a successful login
```

If it won't go healthy, jump to **Troubleshooting** (usually login/MFA).

### Inspect the gateway GUI via VNC (optional, for debugging)

VNC is bound to the VPS's localhost only. Tunnel to it from your laptop:

```bash
# On your laptop:
ssh -L 5900:127.0.0.1:5900 <user>@<vps-ip>
# then point a VNC client at localhost:5900, password = VNC_SERVER_PASSWORD
```

---

## 6. Dry run — the real finish line

This proves connectivity + config and places **no trades**:

```bash
docker compose run --rm --entrypoint thetagang thetagang \
    --without-ibc --config /etc/thetagang/thetagang.toml --dry-run
```

**Success looks like:** an *Account summary* panel, a *Portfolio positions*
table, a list of proposed orders, and exit code 0. If you see that, the hard part
is done.

> Quotes/prices showing as empty or `0`? You probably lack real-time data for
> those symbols — set `[runtime.account].market_data_type = 3` (delayed) in
> `config/thetagang.toml` and re-run.

---

## 7. Enable real (paper) trading + scheduling

Once the dry run looks right:

1. In `.env`, set `READ_ONLY_API=no` (let the bot actually place orders).
2. Recreate the gateway so it picks up the change, then start the bot + scheduler:

```bash
docker compose up -d --force-recreate ib-gateway
docker compose up -d thetagang scheduler
docker compose logs -f scheduler     # confirm the daily job is registered
```

Run it once on demand to confirm end-to-end (with alerts wired in):

```bash
docker compose exec thetagang \
    python /opt/notify.py thetagang --without-ibc --config /etc/thetagang/thetagang.toml
```

**Let it run on paper for 1–2 weeks.** Watch the logs, Telegram, and the state
DB before risking real money.

---

## 8. Going live

Only after you're satisfied on paper:

1. `.env`: `TRADING_MODE=live`, `API_PORT=4003`, confirm `READ_ONLY_API=no`.
2. `config/thetagang.toml`: `[runtime.watchdog].port = 4003` (live), and set the
   **live** `[runtime.account].number` (starts with `U`).
3. Apply:

```bash
docker compose up -d --force-recreate ib-gateway
docker compose restart thetagang scheduler
```

> ⚠️ Live trading risks real, potentially unlimited losses on short options.
> You own every order this places.

---

## 9. Day-to-day operations

| Task | Command |
|---|---|
| Status | `docker compose ps` |
| Live logs | `docker compose logs -f ib-gateway` / `... thetagang` / `... scheduler` |
| On-demand run | `docker compose exec thetagang python /opt/notify.py thetagang --without-ibc --config /etc/thetagang/thetagang.toml` |
| Dry run | `docker compose run --rm --entrypoint thetagang thetagang --without-ibc --config /etc/thetagang/thetagang.toml --dry-run` |
| Bump gateway | edit `IB_GATEWAY_TAG` in `.env` → `docker compose pull ib-gateway && docker compose up -d ib-gateway` |
| Bump ThetaGang | edit `THETAGANG_VERSION` in `thetagang/Dockerfile` → `docker compose build thetagang && docker compose up -d thetagang` |
| Stop everything | `docker compose down` |

### Backups

Keep trade history and avoid redoing gateway login:

```bash
# State DB + gateway settings
cp data/thetagang.db ~/backups/thetagang-$(date +%F).db
tar czf ~/backups/tws_settings-$(date +%F).tgz tws_settings/
```

(Or just snapshot the VPS volume on a schedule.)

---

## 10. Troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| Gateway never goes "healthy"; login loops | MFA enabled on the user, or wrong creds | Use the secondary user from §1 with **MFA disabled**; double-check `TWS_USERID`/`TWS_PASSWORD`. |
| "Competing live session" / no market data | The same user is logged in elsewhere (web portal, desktop, another instance) | Log out everywhere else; only the gateway should hold the session. |
| Dry run: empty/zero account data, `NetLiquidation` error | Wrong account number, or wrong port for the mode | Paper → `DU...` + watchdog port **4004**; live → `U...` + **4003**. |
| Dry run: empty/zero **quotes/prices** (or nothing priced) | No real-time data subscription, but `market_data_type = 1` (live) | Set `[runtime.account].market_data_type = 3` (delayed) in `config/thetagang.toml`, or activate IBKR real-time data. |
| `NoValidContractsError` / no orders proposed | Thin option chains, OI filter, or write thresholds not met | Expected sometimes; try fewer/more-liquid symbols, or check `minimum_open_interest` and write thresholds. |
| Connection refused to `ib-gateway:4004` | Gateway not healthy yet, or bot started too early | Wait for `docker compose ps` to show healthy; the bot already `depends_on` the healthcheck. |
| No Telegram alerts | Token/chat unset or wrong | Verify `TELEGRAM_BOT_TOKEN`/`TELEGRAM_CHAT_ID`; message your bot once so it can DM you. |
| Bot runs but never trades | `READ_ONLY_API=yes`, or market closed (`action_when_closed="exit"`) | Set `READ_ONLY_API=no` and recreate the gateway; run during market hours. |
| Can't reach VNC | Bound to localhost by design | Use the SSH tunnel from §5. |

### Useful diagnostics

```bash
docker compose logs --tail=200 ib-gateway     # gateway login/session
docker compose logs --tail=200 thetagang      # bot run output
docker stats --no-stream                       # memory pressure (OOM?)
sqlite3 data/thetagang.db '.tables'            # inspect state (if sqlite3 installed)
```
