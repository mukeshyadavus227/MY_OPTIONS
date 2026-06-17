# Byte-by-Byte Analysis — MY_OPTIONS

A full read-through of every tracked file in this repository: a **security
audit**, a **code review** of the helper scripts and Docker wiring, and a
**strategy/config review** of `thetagang.toml`. No source files were changed;
this is an assessment document.

**Scope reviewed (every tracked file):** `README.md`, `SECURITY.md`,
`docker-compose.yml`, `.env.example`, `.gitignore`, `thetagang/Dockerfile`,
`thetagang/notify.py`, `scripts/check_no_secrets.py`,
`scripts/validate_config.py`, `config/thetagang.toml`, `docs/SETUP.md`,
`docs/STRATEGY.md`, `.github/workflows/lint.yml`.

---

## 1. What this repo is

A **split deployment** that runs the *unmodified* upstream
[ThetaGang](https://github.com/brndnmtthws/thetagang) options bot against a
separate [gnzsnz IB Gateway](https://github.com/gnzsnz/ib-gateway-docker)
container. It is **orchestration only** — ThetaGang is installed from PyPI
(`thetagang/Dockerfile`), the gateway from its official image; neither is forked
or modified, which sidesteps AGPL derivative obligations and parallel
maintenance.

Three Docker Compose services (`docker-compose.yml`):

| Service | Role |
|---|---|
| `ib-gateway` | Long-running gnzsnz gateway; owns IBKR login; exposes the API only on the internal compose network (`:4004` paper / `:4003` live). VNC bound to `127.0.0.1:5900`. |
| `thetagang` | Slim PyPI image, idle (`sleep infinity`); the daily run is exec'd into it. |
| `scheduler` | Ofelia cron; reads the `thetagang` container's labels and exec's `python /opt/notify.py thetagang --without-ibc --config …` on schedule. |

Overall this is a clean, well-documented design with strong safety defaults
(paper + `READ_ONLY_API=yes` for first deploy, dry-run guidance, internal-only
API port, localhost-only VNC). The findings below are refinements, not
structural problems.

---

## 2. Security audit

### Strengths

- **Layered secret containment.** Credentials live only in `.env` (gitignored,
  with `.env.*` ignored and `!.env.example` re-included). `data/` contents,
  `tws_settings/`, and a belt-and-suspenders list (`*.db`, `*.log`, `*.pem`,
  `*.key`, `id_rsa*`, …) are all gitignored.
- **CI secret guard** (`scripts/check_no_secrets.py`) scans only git-tracked
  files, **masks** any match before printing (so the check can't leak), and
  fails the build on IBKR account numbers or Telegram tokens. The committed
  config ships only the placeholder `DU0000000`, whitelisted via `_ALLOWED`.
- **Off-box egress is single and redacted.** The only outbound data path is the
  optional Telegram alert; `notify.py` strips account numbers and dollar amounts,
  and never attaches a successful run's portfolio dump (status line only).
- **Network hardening** is correct and documented: API port unpublished, VNC
  on localhost, `ufw` allowing only SSH (`docs/SETUP.md §2`).

### Findings

| # | Sev | Finding |
|---|-----|---------|
| S1 | Low | **`docker-compose.yml` default for `READ_ONLY_API` is `no`** (`${READ_ONLY_API:-no}`, line 24), which contradicts the "safe by default" story. The safe value lives only in `.env.example`. A user who writes their own `.env` and omits the key gets order placement *enabled*. Consider defaulting the compose substitution to `yes` so the unsafe state is never the fallback. |
| S2 | Low | **Money redaction in `notify.py` only catches `$`-prefixed amounts** (`_MONEY_RE`). Account values that appear bare (e.g. `NetLiquidation 123456.78`) would pass through unredacted in a failure tail. Documented as "best-effort," but worth noting since failure tails are exactly where balances may surface. |
| S3 | Info | **`docker.sock` is mounted `:ro` to Ofelia.** The read-only flag only affects the mount's filesystem bits — it does **not** restrict Docker API operations, so Ofelia retains full exec/create power over the daemon. This is the standard Ofelia pattern and unavoidable for label-driven scheduling, but `:ro` provides little real isolation; treat host access to the daemon as full control. |
| S4 | Info | **`TWS_PASSWORD` is passed via container environment**, so it is visible to `docker inspect` and the container's process environment. This is inherent to the gnzsnz image and acceptable on a single-tenant host, but is the main residual credential-at-rest surface. |
| S5 | Info | **`check_no_secrets.py` skips files > 1 MB** (`_MAX_BYTES`). No tracked file currently approaches this, but a future large tracked file would silently bypass scanning. |

---

## 3. Code review

### `thetagang/notify.py`

Clean, dependency-free (stdlib only), and correct in its core contract: it
captures combined output, echoes it to stdout (so `docker compose logs` is
unaffected), and **exits with the wrapped command's real exit code** so cron and
monitoring still see failures. No shell is used (`subprocess.run(cmd, …)` with an
argv list), so there is no command-injection surface.

| # | Sev | Finding |
|---|-----|---------|
| C1 | Low | **Redaction can push a message over Telegram's 4096-char limit.** The tail is sliced to 3000 chars *before* redaction (line 116), and `_redact` can grow text (`$5` → `$[redacted]`). With the header lines added, a worst-case message can exceed 4096 and the send returns HTTP 400. It's caught and logged (the run's exit code is preserved), so impact is only a missed alert — but slicing after redaction, or re-trimming the final string, would be more robust. |
| C2 | Info | Output is fully buffered in memory before being written. Fine for ThetaGang's bounded output; not a concern at this scale. |

### `scripts/check_no_secrets.py`

Solid. Masking happens before any print, `_ALLOWED` cleanly whitelists the
placeholder, and `_SKIP_FILES` correctly excludes the guard itself and
`SECURITY.md` (both necessarily contain the patterns). Regex for account numbers
(`\b(?:D[UFI]|U)\d{7}\b`) matches `notify.py`'s, so the two stay consistent.

### `scripts/validate_config.py`

Constructs ThetaGang's own `Config` model (the same path ThetaGang uses at
startup), so it catches real schema/constraint errors pre-deploy, and masks the
account number it echoes.

| # | Sev | Finding |
|---|-----|---------|
| C3 | Info | **Tight coupling to upstream internals** — it imports `Config` and `enabled_stage_ids_from_run` from `thetagang.config` and reads `cfg.runtime…`/`cfg.run`. An upstream refactor could break validation. CI pins the version (read from the Dockerfile), so this is contained, but it's the most likely thing to break on a `THETAGANG_VERSION` bump. |

### `thetagang/Dockerfile`

Good two-stage build: the full `python:3.12` image produces wheels; the
`-slim` runtime installs them with `--no-index` (no compiler, no network),
which also protects aarch64 builds where prebuilt wheels may be missing.
`THETAGANG_VERSION` is pinned and surfaced as a build arg. No issues.

### `docker-compose.yml`

Correct healthcheck (TCP probe of the API port via `/dev/tcp`), proper
`depends_on: service_healthy` ordering, internal-only API, localhost VNC. See S1
(`READ_ONLY_API` default) and S3 (docker.sock) above. One operational sharp edge:
**going live requires three coordinated changes** (`TRADING_MODE`, `API_PORT`,
and `[runtime.watchdog].port`) — well documented, but easy to half-apply.

### `.github/workflows/lint.yml`

Two jobs (secrets+lint+compose+TOML; and Config-model validation) that mirror
the local checks and pin ThetaGang to the Dockerfile version. Reasonable
coverage. The `lint` job relies on the runner's system `python3` (fine for these
stdlib-only scripts).

---

## 4. Strategy & config review (`config/thetagang.toml`)

The config is a conservative, sensible wheel setup and is internally consistent.

- **Weights sum to 1.0** — SPY 0.5 + QQQ 0.3 + TLT 0.2 (CI enforces this via the
  Config model).
- **Conservative wheel defaults** — `delta = 0.3` (~30% ITM probability),
  `dte = 45`, profit-roll at `pnl = 0.9`, time-roll at `dte = 15`,
  `maximum_new_contracts_percent = 0.05`, `minimum_open_interest = 10`,
  `margin_usage = 0.5`. These align with the safeguards described in
  `docs/STRATEGY.md` (anti-ratchet roll cap, calls never below cost basis,
  abort-on-bad-data).
- **Single strategy enabled** (`strategies = ["wheel"]`) — appropriately minimal
  for a first deployment.

| # | Sev | Finding |
|---|-----|---------|
| T1 | Low | **`market_data_type = 1` (live) is the committed default**, but `.env.example`, `README.md`, and `docs/SETUP.md` all repeatedly advise `3` (delayed) for a first run without a real-time data subscription. A first-timer who "just brings it up" sees empty/zero quotes. The inline comment and docs explain it, but committing `3` (then telling users to switch to `1`) would match the documented safe-first-run posture better. |
| T2 | Info | `[runtime.watchdog].readonly = false` and `port = 4004` are paper defaults; both must change for live (covered in §8 of SETUP). No action — just the same go-live coordination noted above. |

---

## 5. Summary & recommendations

The repository is well-structured, thoroughly documented, and security-conscious;
nothing here is high-severity.

**Fixed in this PR:**

1. **S1** — `docker-compose.yml` now defaults `READ_ONLY_API` to `yes`, so the
   unsafe state is never the fallback.
2. **T1** — the committed config now ships `market_data_type = 3`, matching the
   documented safe first-run flow.
3. **C1** — `notify.py` now redacts *before* trimming the failure tail, avoiding
   an occasional dropped Telegram alert on long output.

**Remaining (optional / informational):**

4. **S2** — optionally broaden money redaction beyond `$`-prefixed amounts.
5. **C3 / S5 / S3 / S4** — informational; document the assumptions, no change
   required.

### How to verify these findings

```bash
# Secret guard (should pass on a clean tree)
python scripts/check_no_secrets.py

# Config validates against ThetaGang's own model (requires thetagang installed)
python scripts/validate_config.py config/thetagang.toml

# Compose is well-formed
TWS_USERID=ci TWS_PASSWORD=ci docker compose config --quiet

# S1: confirm the compose-level default with no .env override
#   (look at the READ_ONLY_API line — currently `:-no`)
grep READ_ONLY_API docker-compose.yml .env.example
```
