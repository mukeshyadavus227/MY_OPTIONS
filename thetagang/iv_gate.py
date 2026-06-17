#!/usr/bin/env python3
"""
IV-rank gate for ThetaGang (Study 2: selling only when implied vol is elevated lifted
Sharpe 1.23 -> 1.40). Wraps the ThetaGang run like notify.py does:

    Ofelia command:
      python /opt/iv_gate.py thetagang --without-ibc --config /etc/thetagang/thetagang.toml

Logic each run:
  - Compute SPX IV-rank = percentile of the latest VIX close within the trailing 252
    sessions (CBOE VIX history; cached so a network blip can't stall trading).
  - IV-rank >= IV_RANK_MIN (default 40)  -> run the config AS-IS (write new puts).
  - IV-rank <  IV_RANK_MIN               -> "manage-only": write a temp config copy
    with the marked puts block disabled (red=false) so NO new puts are opened; existing
    positions are still rolled/managed and covered calls still written.
ThetaGang itself is run unchanged (orchestration only).

Env: IV_RANK_MIN (default 40), VIX_CACHE (default /etc/thetagang/data/vix_cache.csv),
     IV_GATE_DISABLE=1 to bypass (always run as-is).
"""
import os, sys, re, csv, io, urllib.request, subprocess, datetime

CBOE = "https://cdn.cboe.com/api/global/us_indices/daily_prices/VIX_History.csv"
CACHE = os.environ.get("VIX_CACHE", "/etc/thetagang/data/vix_cache.csv")
THRESH = float(os.environ.get("IV_RANK_MIN", "40"))

def log(m): print(f"[iv_gate] {m}", flush=True)

def fetch_vix_closes():
    """Return list of (date, close) ascending. Try CBOE, fall back to cache."""
    rows = []
    try:
        req = urllib.request.Request(CBOE, headers={"User-Agent": "Mozilla/5.0"})
        data = urllib.request.urlopen(req, timeout=30).read().decode()
        for r in csv.DictReader(io.StringIO(data)):
            try: rows.append((r["DATE"], float(r["CLOSE"])))
            except (KeyError, ValueError): pass
        if rows:
            try:
                os.makedirs(os.path.dirname(CACHE), exist_ok=True)
                with open(CACHE, "w") as f: f.write(data)
            except OSError: pass
            log(f"fetched {len(rows)} VIX rows from CBOE")
            return rows
    except Exception as e:
        log(f"CBOE fetch failed ({e}); using cache")
    try:
        with open(CACHE) as f:
            for r in csv.DictReader(f):
                try: rows.append((r["DATE"], float(r["CLOSE"])))
                except (KeyError, ValueError): pass
    except OSError:
        log("no cache available")
    return rows

def iv_rank():
    rows = fetch_vix_closes()
    if len(rows) < 60:
        return None
    closes = [c for _, c in rows][-252:]
    latest = closes[-1]
    window = closes[:-1] or closes
    pct = 100.0 * sum(1 for x in window if x <= latest) / len(window)
    log(f"VIX latest={latest:.2f}  IV-rank(252d percentile)={pct:.0f}  threshold={THRESH:.0f}")
    return pct

def make_manage_only(cfg_path):
    """Write a temp config copy with the marked puts block disabled (red=false)."""
    with open(cfg_path) as f: txt = f.read()
    new = re.sub(r"(red\s*=\s*)true(\s*#\s*IVGATE-PUTS-RED)", r"\1false\2", txt)
    if new == txt:
        log("WARNING: IVGATE-PUTS-RED marker not found; running config as-is")
        return cfg_path
    tmp = cfg_path + ".manageonly.tmp"
    with open(tmp, "w") as f: f.write(new)
    log(f"low IV -> manage-only config: {tmp} (no new puts)")
    return tmp

def main():
    argv = sys.argv[1:]
    if not argv:
        log("usage: iv_gate.py <thetagang cmd...> --config <path>"); sys.exit(2)
    # find --config value
    cfg = None
    for i, a in enumerate(argv):
        if a == "--config" and i + 1 < len(argv): cfg = argv[i + 1]
        elif a.startswith("--config="): cfg = a.split("=", 1)[1]
    if os.environ.get("IV_GATE_DISABLE") == "1" or not cfg or not os.path.exists(cfg):
        log("gate bypassed (disabled or no config) -> running as-is")
    else:
        rk = iv_rank()
        if rk is not None and rk < THRESH:
            new_cfg = make_manage_only(cfg)
            argv = [new_cfg if a == cfg else a for a in argv]
            argv = [(a.split("=")[0] + "=" + new_cfg) if a.startswith("--config=") else a for a in argv]
        else:
            log("IV elevated (or unknown) -> writing new puts as normal")
    log("exec: " + " ".join(argv))
    sys.exit(subprocess.call(argv))

if __name__ == "__main__":
    main()
