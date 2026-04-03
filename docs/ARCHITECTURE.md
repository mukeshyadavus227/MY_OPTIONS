# Architecture

## ACSIL Compilation Model

Sierra Chart uses the **Advanced Custom Study Interface Library** (ACSIL). Key constraints:

- All `.cpp` files in `ACS_Source/` are compiled into a **single DLL**
- `SCDLLName("name")` registers the DLL identity
- `SCSFExport scsf_FunctionName(SCStudyInterfaceRef sc)` exports individual studies
- Sierra Chart calls the study function on every bar (with `sc.AutoLoop = 1`)
- `sierrachart.h` is provided by Sierra Chart in the `ACS_Source/` directory

### Why Header-Only Decomposition

Since Sierra Chart compiles all `.cpp` files together, having multiple `.cpp` files with their own `SCDLLName()` causes conflicts. Our modularization uses **header files** (`#include`-ed into the single `.cpp` entry point) to maintain clean code separation without breaking the ACSIL build model.

## Code Organization

```
EdgeComposite_V2.5.cpp          Orchestrator: SetDefaults, main loop, entry/exit dispatch
  |
  +-- include/edge_common.h     Persistent state indices (PID_/PFD_ constants)
  |                             EdgePersistentState struct + bind/reset functions
  |
  +-- include/edge_indicators.h CalcATR_EMA, CalcRSI, CalcRSquared
  |
  +-- include/edge_vwap.h       UpdateVWAP (daily-resetting VWAP with deviation)
  |
  +-- include/edge_time.h       CalcMinsFromOpen, GetBarDate, GetSessionStartMins
  |
  +-- include/edge_risk.h       CalcPositionSize, CheckDailyLimits,
  |                             UpdateTrailingStop, CalcTradePnL
  |
  +-- strategies/edge_a_*.h     TrackOpeningRange, FinalizeOpeningRange, TryEdgeA_Entry
  |
  +-- strategies/edge_b_*.h     TryEdgeB_Entry
```

## Data Flow (Per Bar)

```
1. SetDefaults (first call only)
2. Simulation mode guard
3. Tick size / currency guards
4. Bind persistent state
5. Full recalculation reset (index 0)
6. Warmup check
7. Calculate indicators: ATR -> RSI -> R-squared
8. Calculate VWAP + deviation
9. Volatility filter (ATR percentile)
10. Session time (minutes from open)
11. New day reset
12. Account equity + daily limits
13. Opening range tracking + finalization
14. Broker reconciliation (live mode only)
15. Exit management (trailing stop, stop/target, time exits)
16. Bar closure check
17. Diagnostics (once/day at 60 mins)
18. Entry gates (position, daily limits, volatility)
19. Edge A entry attempt
20. Edge B entry attempt
```

## Persistent State

All state between bars is stored via `sc.GetPersistentInt()` and `sc.GetPersistentFloat()`. These survive bar-to-bar calls and chart recalculations.

**Integer State** (15 slots, indices 0-14): Trade counts, day tracking, OR state, position direction, entry bar, etc.

**Float State** (9 slots, indices 0-8): PnL, OR prices, entry/stop/target prices, trailing watermark, etc.

The `EdgePersistentState` struct bundles all references for clean passing between functions. `BindPersistentState()` creates this struct from the study context.

## Subgraph Allocation

| Index | Name      | Purpose                          | Visible |
|-------|-----------|----------------------------------|---------|
| 0     | SubATR    | ATR values (indicator calc)      | Hidden  |
| 1     | SubRSI    | RSI values + gain/loss arrays    | Hidden  |
| 2     | SubVWAP   | VWAP line + cumulative arrays    | Orange line |
| 3     | SubVWAPDev| VWAP deviation percentage        | Hidden  |
| 4     | SubBuySig | Buy entry signal markers         | Green arrow up |
| 5     | SubSellSig| Sell entry signal markers        | Red arrow down |
| 6     | SubORH    | Opening range high overlay       | Blue dash |
| 7     | SubORL    | Opening range low overlay        | Blue dash |
| 8     | SubLabel  | Reserved                         | Hidden  |
| 9     | SubBuyExit| Buy exit markers                 | Orange arrow down |
| 10    | SubSellExit| Sell exit markers               | Orange arrow up |
| 11    | SubR2     | R-squared regime indicator       | Hidden  |
