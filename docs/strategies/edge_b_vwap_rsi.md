# Edge B: VWAP + RSI Mean Reversion

## Concept

Mean reversion strategy that enters when price deviates significantly from the Volume-Weighted Average Price (VWAP) and RSI confirms an extreme reading. Includes a regime filter that adjusts thresholds based on trend strength.

## Mechanism

### Indicators
- **VWAP**: Daily resetting volume-weighted average price
- **VWAP Deviation**: `((close - vwap) / vwap) * 100%`
- **RSI(7)**: Wilder-smoothed Relative Strength Index, 7-period
- **R-squared**: Linear regression R-squared over 20 bars (trend strength)

### Entry Conditions (30-270 mins from open)

**Long entry**:
- VWAP deviation < `-devThreshold` (price significantly below VWAP)
- RSI < oversold level (default: 20)

**Short entry**:
- VWAP deviation > `+devThreshold` (price significantly above VWAP)
- RSI > overbought level (default: 70)

### Regime Filter (Dynamic Threshold)

When R-squared exceeds the regime threshold (default: 0.7), the market is in a strong linear trend. In this condition, the deviation threshold is widened (from 0.07% to 0.15%) to avoid fading a strong trend.

## Parameters

| Input | Default | Range | Description |
|-------|---------|-------|-------------|
| EdgeB_Enable | Yes | Yes/No | Enable Edge B trading |
| EdgeB_Deviation | 0.07 | 0.01-1.0 | VWAP deviation threshold (%) |
| EdgeB_RSI_OB | 70 | 55-95 | RSI overbought level |
| EdgeB_RSI_OS | 20 | 5-40 | RSI oversold level |
| EdgeB_Stop | 2.0 | 1.0-5.0 | Stop distance as ATR multiple |
| EdgeB_Target | 2.5 | 0.5-5.0 | Target distance as ATR multiple |
| EdgeB_MaxHold | 18 | 1-100 | Maximum bars to hold position |
| EdgeB_Cooldown | 6 | 0-30 | Minimum bars between Edge B trades |
| RegimeFilter_Enable | Yes | Yes/No | Enable R-squared regime filter |
| RegimeFilter_Lookback | 20 | 10-100 | R-squared calculation period |
| RegimeFilter_R2 | 0.7 | 0.3-0.95 | R-squared threshold for trend detection |
| RegimeFilter_WideDeviation | 0.15 | 0.05-1.0 | Wider deviation used in trending regime |

## Exit Conditions

1. **Stop hit**: Price reaches stop price (ATR-based)
2. **Target hit**: Price reaches target price
3. **Max hold**: Position held for `MaxHold` bars
4. **Session flat**: 330 minutes from session open
5. **Trailing stop**: If enabled, activates breakeven then trails

## Risk Notes

- Cooldown prevents rapid re-entry after exits (important in choppy/ranging markets)
- Reward-to-risk floor: `target / stop >= 0.5` required for entry
- Multiple Edge B trades per day are allowed (within daily trade limits)
- Does not trade in the final 90 minutes (capped at 270 mins from open)

## Source Files

- Strategy logic: `src/strategies/edge_b_vwap_rsi.h`
- Entry: `TryEdgeB_Entry()`
- Indicators used: `CalcRSI()`, `CalcRSquared()` from `edge_indicators.h`, `UpdateVWAP()` from `edge_vwap.h`
