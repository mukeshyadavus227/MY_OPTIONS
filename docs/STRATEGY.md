# How ThetaGang Works — Strategy in Plain English

A non-code explanation of what the bot actually does and why. For the deployment
mechanics see [`SETUP.md`](SETUP.md); for the upstream details see the
[ThetaGang README](https://github.com/brndnmtthws/thetagang).

> **One-sentence summary:** ThetaGang is a rules-based, mildly-bullish
> premium-selling bot that takes a portfolio *you* define and patiently sells
> puts and calls against it once a day — collecting volatility premium with
> strong anti-blowup safeguards, in exchange for capped upside and real crash
> risk. It is an income/automation tool, **not** a market-prediction tool.

---

## The most important thing to understand first

**ThetaGang does not pick *what* to trade. You do.** It is not a scanner or a
stock-picker. You give it a fixed list of stocks/ETFs and a target weight for
each (e.g. "SPY 50%, QQQ 30%, TLT 20%"), and its job is to *acquire and maintain*
those positions by **selling options** instead of buying shares outright.

So there is no "equity selection" logic — it works the watchlist you hand it.
That reframes everything below: it's a **portfolio-automation tool that harvests
option premium**, not a trade-finding engine.

---

## What action it takes on each symbol ("The Wheel")

For every symbol on your list, each run, it compares **where you are vs. where
you want to be**:

- **You own less than target** → sell **cash-secured puts** (get paid to maybe
  buy the stock lower).
- **A put was assigned, so now you own shares** → flip to selling **covered
  calls** against them (get paid to maybe sell higher).
- **You've drifted far from target weights** → optionally rebalance by
  buying/selling shares directly.

That cycle — puts → (assignment) → calls → (called away) → puts — is "The
Wheel," collecting premium at each step.

## Directional bias

**Mildly bullish / neutral by design.** Selling puts profits if the stock goes
up, sideways, or only mildly down. Selling covered calls profits sideways or
modestly up. It does **not** short, buy puts to speculate, or bet on big moves.
The only explicitly protective piece is **optional VIX call hedging** (cheap
volatility insurance). Structurally: long-biased, premium-selling,
volatility-harvesting.

## How it times entries (and the "daily candle" myth)

Common misconception: that it waits for the daily candle to close. **It does
not.** It runs as a **scheduled job once a day *during* market hours** (e.g.
10:00am). At that moment it uses **yesterday's close** as a reference and
compares it to the **current live price**.

Its entry filter is a **write threshold**: it only sells new options if the
stock has *moved enough today* vs. yesterday's close — a fixed % (e.g. 1%) or a
volatility-based "sigma" move. Logic: sell **puts when red** (richer premium,
better entry), sell **calls when green**. It isn't predicting direction or
timing a signal — it opportunistically sells into intraday moves that make the
premium worthwhile, places a **live limit order**, and exits. The daily candle
is just a reference price, not a trigger.

## How it picks DTE, delta, and strikes

You set targets; it finds the matching contract:

- **DTE (days to expiry):** configurable target (default ~45 days); it scans the
  chain and keeps expirations within `[target_dte, max_dte]`.
- **Delta (how far out-of-the-money):** target delta (default ~0.30 ≈ ~30% chance
  of finishing in-the-money). Lower = safer, less premium; higher = riskier, more
  premium.
- **Strike:** falls out of the delta + DTE filters, then capped by optional
  **strike limits** (e.g. "never sell a put above $400"). Illiquid contracts are
  filtered out (minimum open interest).
- **Spreads:** it primarily sells **single short legs** (naked puts, covered
  calls). It does **not** build spreads for you. It can *account for* long legs
  you hold yourself (PMCC/calendars) but won't buy the long leg — you manage
  those manually.

## How it takes profit

Profit is realized continuously by **rolling or closing**, not by holding to
expiry:

- **Profit-taking roll:** when an option has earned most of its premium (default
  **90% of max profit**), close it and open a new one further out — banking the
  gain, restarting the cycle.
- **Time-based roll:** as expiry nears (default **≤15 days**) and the position is
  profitable, roll forward to keep the premium engine running and avoid
  expiration/assignment surprises.
- **Optional close** at a profit target instead of rolling.

## How it manages risk

The best-engineered part of the system:

- **Anti-ratchet roll cap (the crown jewel):** when rolling a *losing* put up, it
  raises the strike only by the net credit collected. This stops the classic
  death-spiral of rolling to ever-higher strikes and ballooning margin until the
  account blows up.
- **Covered calls never below cost basis:** it won't sell a call that locks in a
  loss on shares you own.
- **Buying-power / margin limits:** sizing is capped by a configurable fraction
  of net liquidation value; per-run limits prevent piling on all at once.
- **ITM puts are left to be assigned** (you wanted the stock anyway) rather than
  chased.
- **Abort-on-bad-data:** if it can't get a trustworthy snapshot of positions, it
  **refuses to trade** rather than act on incomplete info.
- **Exchange-hours gating, dry-run mode, optional read-only API, VIX hedging.**

What it does **not** protect against: a large, fast crash. Selling puts has real
downside — a gap-down obligates you to buy high and the premium won't cover the
loss. It is **not** "free money."

---

## Strengths

- **Disciplined and unemotional** — same rules daily; no FOMO, no panic.
- **Premium harvesting** — exploits IV tending to exceed realized volatility.
- **Excellent blowup safeguards** — the roll cap and cost-basis rules are smart.
- **Highly configurable and transparent** — dry-run, full logs, audit DB.
- **Low-touch** — designed for once-a-day, cron-friendly operation.
- **You stay in control** of the universe and risk parameters.

## Weaknesses / honest limitations

- **You must pick the stocks** — no edge in *selection*; bad picks = bad results.
- **Capped upside** — covered calls cut off big rallies; you trade tail-upside
  for steady premium.
- **Unlimited-ish downside** — naked puts in a crash are the core risk;
  volatility harvesting fails exactly when markets trend hard down.
- **Assumes IV > realized vol** — when false (calm grind-ups or violent crashes),
  it loses.
- **Capital-intensive** — need enough to hold 100+ shares per symbol if assigned.
- **Operationally fragile** — depends on a flaky IBKR Gateway, headless
  login/MFA, and an always-on machine; many moving parts.
- **No intraday reaction** — once-daily can't respond to fast events.
- **Complex newer features** (regime rebalancing) are powerful but hard to reason
  about and still being refined upstream.

---

## Mental model

Think of ThetaGang as a **patient, rule-following options-income desk** for a
portfolio you've already decided on. It won't tell you *what* to own or *where
the market is going*. It will, every day, sell sensible premium against your
chosen positions, take profits mechanically, roll to avoid trouble, and protect
you from the one mistake that ruins option sellers (over-ratcheting losing
rolls). In calm and choppy markets it grinds out income; in a sharp crash it will
lose money like any put-seller. Used on liquid underlyings, with conservative
deltas and sizing, on money you can afford to deploy into shares — that's the
intended use.
