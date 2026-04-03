# Contributing

Guidelines for developing and extending the EdgeComposite trading system.

## Adding a New Strategy (Edge C, D, etc.)

1. **Create header**: `src/strategies/edge_c_<name>.h`
2. **Implement** a `TryEdgeC_Entry()` function following the Edge A/B pattern:
   - Accept `SCStudyInterfaceRef`, `EdgePersistentState&`, indicator values, and relevant `SCInputRef`s
   - Return `true` if a trade was entered
   - Use `CalcPositionSize()` from `edge_risk.h` for sizing
   - Update persistent state (`st.inPos`, `st.entryPrice`, etc.) on entry
3. **Register inputs** in the SetDefaults block of `EdgeComposite_V2.5.cpp` (or create a new study file)
4. **Add the call** in the Entry Logic section of the main study function
5. **Document** the strategy in `docs/strategies/edge_c_<name>.md`

## Adding a New Indicator

1. Add the function to `src/include/edge_indicators.h` (or create a new header if unrelated)
2. All indicator functions must be `static` and take `SCStudyInterfaceRef` as first argument
3. Store intermediate state in subgraph extra arrays (`SubXxx.Arrays[n]`) not in global variables

## Code Style

- Follow existing Sierra Chart ACSIL conventions
- Use `constexpr int` for persistent state indices (never hardcode index numbers)
- Prefix persistent int indices with `PID_`, float indices with `PFD_`
- All helper functions must be `static` (avoids linker conflicts when Sierra Chart compiles multiple studies)
- Keep `#pragma once` at top of all headers

## Creating a New Strategy Version

When making significant changes, create a new study file rather than modifying the existing one:

1. Copy `src/EdgeComposite_V2.5.cpp` to `src/EdgeComposite_V3.0.cpp`
2. Update `SCDLLName("EdgeComposite_V3.0")` and `scsf_EdgeComposite_V3`
3. This allows running both versions side-by-side in Sierra Chart
4. Shared headers remain version-agnostic

## Testing

- **Backtest**: Use Sierra Chart's Chart Replay with `GlobalTradeSimulationIsOn = true`
- **Validation**: Compare trade signals between old and new versions on the same data
- **Live sim**: Run in simulation mode before enabling `EnableLiveTrading`
- See `tests/README.md` for detailed testing approach

## Branching

- `main` -- stable, tested versions only
- Feature branches for new strategies or significant changes
- Tag releases: `v2.5.0`, `v2.5.1`, etc.
