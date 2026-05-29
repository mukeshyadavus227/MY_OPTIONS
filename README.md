# myoptions

A small, **zero-dependency** options-analytics toolkit in pure Python. It gives
you the options math that every trading project ends up re-implementing —
pricing, Greeks, implied volatility, multi-leg payoffs, gamma exposure, and
position sizing — in one tested, importable place.

Because the core has **no third-party runtime dependencies** (only the Python
standard library), it can be vendored into or imported by any project in the
stack — data pipelines, backtesters, execution engines — without dragging in
numpy/scipy/pandas.

## Features

| Module | What it does |
|--------|--------------|
| `myoptions.black_scholes` | Black-Scholes-Merton pricing (calls/puts, dividend yield, Black-76 via `q=r`) |
| `myoptions.greeks` | delta, gamma, vega, theta, rho + higher-order **vanna, charm, vomma, speed** |
| `myoptions.implied_vol` | Newton-Raphson IV solver with robust bisection fallback |
| `myoptions.payoff` | Multi-leg `Strategy`/`Leg` payoff & P&L engine (break-evens, max profit/loss) |
| `myoptions.strategies` | Ready-made builders: verticals, straddle, strangle, iron condor, butterfly, covered call, cash-secured put, collar, protective put |
| `myoptions.gex` | Gamma Exposure (GEX), per-strike profile, and gamma-flip location |
| `myoptions.sizing` | Kelly criterion (binary & continuous) and fractional Kelly |

## Install

```bash
pip install -e .          # from a clone
# or just copy src/myoptions/ into your project — it's pure stdlib
```

Requires Python 3.8+.

## Quick start

```python
from myoptions import black_scholes as bs, greeks as g
from myoptions.implied_vol import implied_vol

# Price a 1-year ATM call: S=100, K=100, r=5%, sigma=20%
print(bs.price(100, 100, 1.0, 0.05, 0.20, "call"))   # 10.4506

# Full trader-friendly Greeks (vega per 1 vol-pt, theta per day)
print(g.all_greeks(100, 100, 1.0, 0.05, 0.20, "call"))

# Recover implied vol from a market price
print(implied_vol(10.4506, 100, 100, 1.0, 0.05, "call"))  # ~0.20
```

### Build and analyse a spread

```python
from myoptions import strategies as st

ic = st.iron_condor(
    put_long_strike=90,  put_long_premium=0.5,
    put_short_strike=95, put_short_premium=1.5,
    call_short_strike=105, call_short_premium=1.5,
    call_long_strike=110,  call_long_premium=0.5,
)
res = ic.analyze(spot_min=70, spot_max=130)
print("credit:", -res.net_debit)        # 200.0
print("max profit:", res.max_profit)    # 200.0
print("max loss:", res.max_loss)        # -300.0
print("break-evens:", res.breakevens)   # ~[93.0, 107.0]
```

### Dealer gamma exposure (GEX)

```python
from myoptions.gex import ChainRow, compute_gex, gamma_flip

chain = [
    ChainRow(strike=95,  kind="put",  open_interest=5000, iv=0.25, t=0.05),
    ChainRow(strike=105, kind="call", open_interest=5000, iv=0.25, t=0.05),
]
print(compute_gex(chain, spot=100).total)          # $ gamma per 1% move
print(gamma_flip(chain, spot_lo=80, spot_hi=120))  # spot where net GEX = 0
```

### Position sizing

```python
from myoptions.sizing import kelly_binary, fractional_kelly

f = kelly_binary(win_prob=0.6, win_loss_ratio=1.0)  # 0.20
print(fractional_kelly(f, fraction=0.5))            # 0.10 (half-Kelly)
```

See `examples/demo.py` for a runnable end-to-end walkthrough.

## Conventions

* Times are in **years** (e.g. `30/365` for 30 days).
* Rates and vols are **annualised, continuous** decimals (`0.05` = 5%).
* `q` is the continuous **dividend yield** (`0` for non-payers; `q=r` ⇒ Black-76).
* Greeks are raw partial derivatives unless a `per_pct` / `per_day` flag (or
  `all_greeks`) requests trader units.

## Testing

```bash
pip install -e ".[dev]"
pytest
```

81 tests cover textbook reference values **and** finite-difference cross-checks
of every Greek (so a wrong formula or sign is caught regardless of tables).

## License

MIT
