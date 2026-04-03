# Parameter Reference

All 32 configurable inputs for EdgeComposite V2.5, grouped by function.

## Global Parameters

| # | Input | Type | Default | Min | Max | Description |
|---|-------|------|---------|-----|-----|-------------|
| 0 | ATR Period | int | 14 | 5 | 50 | EMA-smoothed ATR lookback period |
| 1 | RSI Period | int | 7 | 2 | 30 | Wilder RSI calculation period |
| 2 | Max Daily Trades | int | 5 | 1 | 20 | Maximum trades per session |
| 3 | Daily Loss % | float | 2.0 | 0.5 | 10.0 | Max daily loss as % of equity |
| 4 | Risk % | float | 1.0 | 0.1 | 5.0 | Risk per trade as % of equity |
| 21 | Enable Live Trading | bool | No | - | - | Send orders to trade service |
| 29 | Warmup Bars | int | 30 | 10 | 100 | Bars to skip at start for indicator warmup |
| 31 | Fallback Equity | float | 25000 | 1000 | 1000000 | Account balance fallback if not available |

## Edge A: Opening Fade

| # | Input | Type | Default | Min | Max | Description |
|---|-------|------|---------|-----|-----|-------------|
| 5 | EdgeA Enable | bool | Yes | - | - | Enable Opening Fade strategy |
| 6 | EdgeA Min Range | float | 0.3 | 0.1 | 3.0 | Minimum OR range (ATR multiple) |
| 7 | EdgeA Stop | float | 2.5 | 1.0 | 5.0 | Stop distance (ATR multiple) |
| 8 | EdgeA Target | float | 3.0 | 0.5 | 5.0 | Target distance (ATR multiple) |
| 9 | EdgeA Max Hold | int | 24 | 1 | 100 | Max bars to hold |
| 30 | Overnight Filter | bool | Yes | - | - | Require overnight gap alignment |

## Edge B: VWAP + RSI

| # | Input | Type | Default | Min | Max | Description |
|---|-------|------|---------|-----|-----|-------------|
| 10 | EdgeB Enable | bool | Yes | - | - | Enable VWAP/RSI strategy |
| 11 | EdgeB Deviation | float | 0.07 | 0.01 | 1.0 | VWAP deviation threshold (%) |
| 12 | EdgeB RSI OB | int | 70 | 55 | 95 | RSI overbought level |
| 13 | EdgeB RSI OS | int | 20 | 5 | 40 | RSI oversold level |
| 14 | EdgeB Target | float | 2.5 | 0.5 | 5.0 | Target distance (ATR multiple) |
| 15 | EdgeB Stop | float | 2.0 | 1.0 | 5.0 | Stop distance (ATR multiple) |
| 16 | EdgeB Max Hold | int | 18 | 1 | 100 | Max bars to hold |
| 17 | EdgeB Cooldown | int | 6 | 0 | 30 | Min bars between Edge B trades |

## Volatility Filter

| # | Input | Type | Default | Min | Max | Description |
|---|-------|------|---------|-----|-----|-------------|
| 18 | Vol Max Percentile | float | 0.95 | 0.5 | 1.0 | Max ATR percentile for trading |
| 19 | Vol Min Percentile | float | 0.10 | 0.0 | 0.5 | Min ATR percentile for trading |
| 20 | Vol Lookback | int | 4000 | 10 | 10000 | Bars for ATR percentile calculation |

## Trailing Stop

| # | Input | Type | Default | Min | Max | Description |
|---|-------|------|---------|-----|-----|-------------|
| 22 | Trail Enable | bool | No | - | - | Enable trailing stop/breakeven |
| 23 | Trail ATR | float | 1.5 | 0.5 | 5.0 | Trail distance (ATR multiple) |
| 24 | Profit Trigger | float | 1.0 | 0.3 | 5.0 | Profit to trigger breakeven (ATR multiple) |

## Regime Filter

| # | Input | Type | Default | Min | Max | Description |
|---|-------|------|---------|-----|-----|-------------|
| 25 | Regime Enable | bool | Yes | - | - | Enable R-squared regime detection |
| 26 | Regime Lookback | int | 20 | 10 | 100 | R-squared calculation period |
| 27 | Regime R2 Threshold | float | 0.7 | 0.3 | 0.95 | R-squared level for "trending" |
| 28 | Regime Wide Deviation | float | 0.15 | 0.05 | 1.0 | Wider VWAP deviation in trending regime |
