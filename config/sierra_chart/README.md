# Sierra Chart Setup

## Chart Configuration

1. **Instrument**: MNQ (Micro E-mini Nasdaq 100 Futures)
2. **Timeframe**: 5-minute bars
3. **Session template**: CME Globex - US Index Futures (RTH: 9:30 AM - 4:00 PM ET)

## Applying the Study

1. Open an MNQ 5-minute chart
2. Go to **Analysis > Studies on Chart**
3. Click **Add Custom Study**
4. Select **Edge Composite V2.5**
5. Configure inputs as needed (see `config/presets/` for preset values)

## Session Template

The study relies on `sc.SessionStartTime()` returning the RTH session open (typically 9:30 AM ET = 930). Ensure your chart uses a CME session template that defines this correctly.

For custom session templates:
- Session start must align with regular trading hours open
- The study calculates all time-based logic relative to session start

## Simulation vs Live

- **Simulation mode** (`GlobalTradeSimulationIsOn`): Orders stay within Sierra Chart's sim engine. Safe for backtesting and chart replay.
- **Live mode**: Set `EnableLiveTrading = Yes` in study inputs. Orders are sent to your connected trade service. The study automatically disables live orders when simulation mode is active (V2.5 safety fix).

## Recommended Chart Settings

- **Chart Update Interval**: 100-500ms (faster = more responsive trailing stops)
- **Maximum Historical Bars**: 10,000+ (needed for volatility filter lookback)
- **Allow Trading From Chart**: Yes (if you want manual override capability)
