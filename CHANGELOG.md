# Changelog

All notable changes to EdgeComposite are documented here.
Format based on [Keep a Changelog](https://keepachangelog.com/).

## [2.5] - 2026-03-27

### Fixed
- **CRITICAL**: `SendOrdersToTradeService` now respects `sc.GlobalTradeSimulationIsOn` -- prevents accidental live orders during Sim/Replay
- **CRITICAL**: Removed all non-existent API methods (`IsNewSession`, `GetSecondsSince`, etc.)
- **CRITICAL**: Position tracking uses persistent vars + `GetTradePosition()` only
- **HIGH**: Session time uses `sc.SessionStartTime()` as function call + manual minute math
- **HIGH**: VWAP reset uses `GetDate()` comparison (verified method)
- **HIGH**: Daily PnL tracking implemented correctly with trade-level accounting
- **MEDIUM**: Volatility filter threshold raised from 0.85 to 0.95 (prevents false negatives)
- **MEDIUM**: Persistent indices use `constexpr` constants (safe reordering)

### Changed
- Broker reconciliation uses `s_SCPositionData` via `GetTradePosition()` instead of deprecated `sc.Position.Quantity`

## [2.5-refactor] - 2026-04-03

### Changed
- Reorganized repository with professional directory structure
- Decomposed monolithic 434-line file into modular headers:
  - `edge_common.h` -- persistent state constants and binding
  - `edge_indicators.h` -- ATR, RSI, R-squared calculations
  - `edge_vwap.h` -- VWAP with daily reset
  - `edge_time.h` -- session time utilities
  - `edge_risk.h` -- position sizing, trailing stop, PnL calculation
  - `edge_a_opening_fade.h` -- Edge A strategy logic
  - `edge_b_vwap_rsi.h` -- Edge B strategy logic
- Main `.cpp` reduced to orchestrator role (~170 lines)
- Added comprehensive documentation, parameter reference, build guide
- Added `.gitignore`, `.gitattributes` for proper Windows/MSVC compatibility
- No behavioral changes -- all logic preserved exactly
