# EDGECOMPOSITE--MNQ

Professional-grade MNQ (Micro E-mini Nasdaq 100) intraday trading system built on Sierra Chart's ACSIL (Advanced Custom Study Interface Library). Designed for analysis, development, and upgrading of automated trading strategies.

## Strategies

| Edge | Strategy | Description |
|------|----------|-------------|
| **A** | Opening Range Fade | Fades opening range breakouts during the first hour. Enters counter-trend after the 15-minute OR is established. |
| **B** | VWAP + RSI Reversion | Mean reversion off VWAP with RSI extremes confirmation. Dynamic threshold via R-squared regime detection. |

Both strategies share a common risk framework: ATR-based position sizing, daily trade/loss limits, trailing stops with breakeven, and session-flat deadlines.

## Quick Start

1. **Copy** the contents of `src/` (including `include/` and `strategies/` subdirectories) into your Sierra Chart `ACS_Source/` folder
2. **Build** via Sierra Chart: *Analysis > Build Custom Studies DLL*
3. **Apply** the study "Edge Composite V2.5" to an MNQ 5-minute chart with CME session template
4. **Configure** inputs via the study settings dialog (see [Parameter Reference](docs/parameters/parameter_reference.md))

> **Important**: Trading is disabled by default (`EnableLiveTrading = No`). Enable only after thorough backtesting.

## Repository Structure

```
src/                    C++ source code (ACSIL studies)
  include/              Shared headers (indicators, risk, time, VWAP, state)
  strategies/           Strategy-specific headers (Edge A, Edge B)
docs/                   Strategy documentation, build guide, architecture
config/                 Sierra Chart setup, parameter presets
data/                   Market data, session templates, reference material
analysis/               Backtests, parameter studies, trade logs, notebooks
scripts/                Utility scripts for analysis and automation
tests/                  Testing approach and validation
```

## Documentation

- [Architecture](docs/ARCHITECTURE.md) -- ACSIL compilation model, code organization, data flow
- [Build Guide](docs/BUILD.md) -- How to compile and deploy
- [Strategy Guide](docs/STRATEGY_GUIDE.md) -- High-level strategy overview
- [Parameter Reference](docs/parameters/parameter_reference.md) -- All 32 configurable inputs
- [Edge A: Opening Fade](docs/strategies/edge_a_opening_fade.md)
- [Edge B: VWAP + RSI](docs/strategies/edge_b_vwap_rsi.md)

## Version

Current: **V2.5** (Compilation-verified)

See [CHANGELOG.md](CHANGELOG.md) for version history.
