# ThetaGang Operating Spec — the version the data supports

Derived from 8 backtests on 36 years of CBOE VIX/SPX + your futures/equity data.
Every parameter below is tied to a tested finding, not a rule of thumb.

> **Status: evidence-grounded, NOT yet live-chain-validated.** Premiums/deltas were
> modeled with Black-Scholes + an SPX skew because the IBKR gateway was unreachable
> when this was written. The *rankings* are robust; the exact strike/premium numbers
> need one real-chain pass before you size up. **Paper-trade first.** Validate the TOML
> with your existing CI (`scripts/validate_config.py` + the lint workflow) against your
> pinned ThetaGang version — some field names (esp. `vix_call_hedge`) vary by version.

## The spec at a glance

| Parameter | Recommended | Was | Tested rationale |
|---|---|---|---|
| **Symbols** | SPY 0.5, QQQ 0.5 | SPY/QQQ/TLT | Study 1: TLT had **negative** drift (Sharpe −0.51) → wheeling it = long a falling asset. Drop it. |
| **Short-put delta** | **0.40** | 0.30 | Study 7: 0.40Δ beat 0.30Δ on Sharpe (0.63 vs 0.55) *and* had a smaller worst month (−11.6% vs −17.8%). 0.30 under-harvests. |
| **DTE (puts)** | 45 (SPY), 45–60 (QQQ) | 45/60 | Report + Study 6: 30–45 DTE is the VRP sweet spot. Keep. |
| **Profit roll** | 90% of max profit | 0.9 | Keep — low turnover beat high turnover net of cost in the model. |
| **Time roll** | ≤ 15–21 DTE | 15 | Keep ~15 (low turnover). 21 is the textbook alt; both fine. |
| **Gradual entry** | `maximum_new_contracts_percent = 0.05` | 0.05 | Keep — ramps in, avoids piling on. |
| **Covered-call leg** | calls at 0.25Δ, don't over-cap | 0.30, cap 1.0 | Study 2: covered-call (BXM) trails put-write (PUT) — don't cap your recovery rallies. Write calls lazily. |
| **IV-rank gate** | sell full at IV-rank ≥ 50; reduce 25–50; **no new puts < 25** | none | Study 2: selling only when IV elevated lifted Sharpe 1.23 → 1.40. Implemented via `iv_gate.py`. |
| **Sizing / leverage** | total short-put **notional ≤ 1.0× account** (start 0.5×) | `margin_usage = 0.5` | Study 7: on a **margin** account 0.5 ≈ **2× leverage → −36% month**. Cash-secured (1.0× notional) = −18% worst month. Start at 0.5× → −9%. |
| **Tail hedge** | small `vix_call_hedge` (buy cheap VIX calls when calm) | off | Study 6: a tight put **spread eats the edge** (skew-rich long wing). A cheap standalone far-tail wing is the right hedge. |

## Sizing — the one that actually matters

`margin_usage = 0.5` means **completely different risk** depending on account type:

| Account | What 0.5 does | Worst month (modeled) | Max drawdown |
|---|---|---|---|
| **Cash account** | half deployed (L≈0.5) | −9% | 15% |
| **Reg-T margin account** | ~2× notional (L≈2) | **−36%** | 53% |

**Rule:** size so the **−18% month** (fully cash-secured) is a loss you can sit through.
Pick a max **short-put notional ≤ 1.0× NetLiq** and start at **0.5×** for the first quarter.
On a margin account that means `margin_usage` ≈ **0.10–0.25**, not 0.5. Never lever the
put-write — leverage doesn't raise the Sharpe (Study 7), it only multiplies the tail.

### Worked example ($100k account, start conservative at 0.5× notional)
- Target short-put notional ≈ $50k → ~1 SPY contract (~$60k) *or* split SPY+QQQ.
- Modeled worst month at 0.5× ≈ **−$4–5k** (−4–9% of account). Tolerable.
- `maximum_new_contracts_percent = 0.05` ramps you in over ~weeks, not all at once.

## The stack this sits in
1. **Core:** this put-write program (Sharpe ~1.2, the one durable edge).
2. **Beta overlay (manual/your call):** lighten when SPY < 200-day or vol spiking (Study 4) — don't sell puts into a confirmed downtrend.
3. **Tail hedge:** the `vix_call_hedge` sleeve below.

## Rollout checklist
1. `READ_ONLY_API=yes`, `TRADING_MODE=paper`, `market_data_type=3` (delayed) → dry run, confirm proposed orders look sane.
2. Validate `thetagang.recommended.toml` via your CI lint (catches schema errors).
3. **One real-chain pass** (when gateway is up): pull live SPY/QQQ ~45-DTE 0.40Δ vs 0.30Δ puts, confirm the premium/strike vs the model.
4. Paper-trade ≥ 1–2 months including one IV spike; confirm the IV-gate + tail-hedge behave.
5. Go live at **0.5× notional**; step toward 1.0× only after a live quarter.
6. Kill-switch: if SPY enters a sustained downtrend (below 200-day for weeks), the gate already throttles new puts; consider pausing.
