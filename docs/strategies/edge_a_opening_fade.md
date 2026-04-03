# Edge A: Opening Range Fade

## Concept

Fades the directional bias established during the first 15 minutes of the trading session. Based on the premise that initial opening moves in MNQ frequently retrace, especially when the opening range is well-defined.

## Mechanism

### Opening Range Formation (0-15 mins)
- Track the highest high and lowest low during the first 15 minutes from session open
- These levels define the Opening Range (OR)

### Direction Determination (at 15 mins)
- Calculate OR midpoint: `(orHigh + orLow) / 2`
- If close > midpoint: bullish bias (orDir = 1)
- If close < midpoint: bearish bias (orDir = -1)
- If close = midpoint: neutral (no trade)

### Entry (15-60 mins)
- **Bullish OR**: SELL (fade the up move)
- **Bearish OR**: BUY (fade the down move)
- Requires OR range >= `MinRange` x ATR

### Filters
- **Overnight filter**: Compares OR midpoint to previous day's close. Skips if the overnight gap does not align with the fade direction (e.g., won't short-fade a bullish OR if price gapped down overnight).
- **Volatility filter**: ATR percentile must be within configured band.

## Parameters

| Input | Default | Range | Description |
|-------|---------|-------|-------------|
| EdgeA_Enable | Yes | Yes/No | Enable Edge A trading |
| EdgeA_MinRange | 0.3 | 0.1-3.0 | Minimum OR range as ATR multiple |
| EdgeA_Stop | 2.5 | 1.0-5.0 | Stop distance as ATR multiple |
| EdgeA_Target | 3.0 | 0.5-5.0 | Target distance as ATR multiple |
| EdgeA_MaxHold | 24 | 1-100 | Maximum bars to hold position |
| OvernightFilter | Yes | Yes/No | Enable overnight gap alignment filter |

## Target Adjustment

The target is dynamically adjusted based on VWAP distance:
- If the VWAP distance from current price exceeds the base target, the target is widened to capture VWAP reversion
- Floor: target cannot be less than 0.5 x ATR

## Exit Conditions

1. **Stop hit**: Price reaches stop price (ATR-based)
2. **Target hit**: Price reaches target price
3. **Max hold**: Position held for `MaxHold` bars
4. **Deadline**: 120 minutes from session open
5. **Session flat**: 330 minutes from session open (hard deadline)
6. **Trailing stop**: If enabled, activates breakeven then trails (shared with Edge B)

## Risk Notes

- Only one Edge A trade per day (once `orTraded` is set, no retry)
- Edge A has priority over Edge B in the entry loop
- Deadline is fixed at 120 minutes (2 hours from open)

## Source Files

- Strategy logic: `src/strategies/edge_a_opening_fade.h`
- OR tracking: `TrackOpeningRange()`, `FinalizeOpeningRange()`
- Entry: `TryEdgeA_Entry()`
