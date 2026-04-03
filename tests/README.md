# Testing

## Approach

ACSIL studies run inside Sierra Chart's runtime and cannot be unit-tested in isolation (they depend on `SCStudyInterfaceRef` and the Sierra Chart data engine). Testing is done through Sierra Chart's built-in tools.

## Testing Methods

### 1. Chart Replay (Primary)
- Load the study on an MNQ 5-minute chart with historical data
- Use **Chart > Chart Replay** to step through bars
- Verify entry/exit signals appear at expected locations
- Check diagnostic messages in the Sierra Chart log (V2.5 DIAG messages at 60 mins)

### 2. Backtest Comparison
- Apply both old and new versions of the study to the same chart
- Compare trade signals (SubBuySig/SubSellSig/SubBuyExit/SubSellExit) bar-by-bar
- Any differences indicate a regression

### 3. Simulation Trading
- Enable trading in simulation mode (`EnableLiveTrading = Yes` while `GlobalTradeSimulationIsOn = true`)
- Run the study live on a simulation account
- Verify order execution, position tracking, and PnL accounting
- Check broker reconciliation messages

### 4. Parameter Sensitivity
- Sweep key parameters (ATR period, RSI thresholds, deviation) across ranges
- Verify the study doesn't crash or produce invalid signals at boundary values
- Document results in `analysis/parameter_studies/`

## Validation Checklist

When modifying the code, verify:

- [ ] Study compiles without errors via Sierra Chart Remote Build
- [ ] No runtime errors in Sierra Chart message log
- [ ] VWAP overlay renders correctly (orange line)
- [ ] Opening range lines appear (blue dashes, first 2 hours)
- [ ] Entry signals match expected conditions
- [ ] Exit signals fire on stop/target/time conditions
- [ ] Daily trade count respects `MaxDailyTrades`
- [ ] Daily PnL tracking resets on new day
- [ ] Simulation mode prevents live order submission
- [ ] Broker reconciliation handles position mismatches
