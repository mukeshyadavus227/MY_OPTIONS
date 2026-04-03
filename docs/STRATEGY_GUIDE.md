# Strategy Guide

## Overview

EdgeComposite V2.5 combines two complementary intraday strategies for MNQ futures, sharing a common risk management framework.

## Edge A: Opening Range Fade

**Concept**: The opening range (first 15 minutes) establishes a directional bias. This strategy fades that bias, betting on mean reversion when the initial move is overextended.

**When it trades**: 15-60 minutes from session open (first hour only).

**Entry logic**:
1. Wait for the 15-minute opening range to complete
2. Determine direction: bullish (close > OR midpoint) or bearish (close < OR midpoint)
3. Verify OR range >= minimum threshold (ATR multiple)
4. Apply overnight filter: skip if the gap direction conflicts with the fade
5. **Sell** if OR is bullish (fade the up move), **Buy** if OR is bearish (fade the down move)

**Key parameters**: `EdgeA_MinRange` (0.3 ATR), `EdgeA_Stop` (2.5 ATR), `EdgeA_Target` (3.0 ATR), `EdgeA_MaxHold` (24 bars).

**Target adjustment**: If VWAP distance exceeds the base target, the target is widened to capture the VWAP reversion.

## Edge B: VWAP + RSI Mean Reversion

**Concept**: When price deviates significantly from VWAP and RSI hits an extreme, a snapback toward VWAP is likely.

**When it trades**: 30-270 minutes from session open (bulk of the trading day).

**Entry logic**:
1. Calculate VWAP deviation percentage
2. Check RSI against overbought/oversold thresholds
3. Apply regime filter: if R-squared > threshold, use wider deviation requirement (trending markets need bigger deviation before reverting)
4. **Buy** if price is below VWAP by threshold AND RSI < oversold
5. **Sell** if price is above VWAP by threshold AND RSI > overbought

**Key parameters**: `EdgeB_Deviation` (0.07%), `EdgeB_RSI_OB` (70), `EdgeB_RSI_OS` (20), `EdgeB_Stop` (2.0 ATR), `EdgeB_Target` (2.5 ATR).

**Cooldown**: Minimum 6 bars between Edge B trades to prevent overtrading in choppy conditions.

## Shared Risk Framework

Both strategies use identical risk management:

- **Position sizing**: Risk-percentage based. Calculates quantity from account equity, risk percentage, and stop distance in ticks.
- **Daily limits**: Maximum trade count and daily loss percentage cap.
- **Trailing stop**: Optional breakeven + trailing stop activated after profit exceeds ATR trigger.
- **Time exits**: Maximum hold period (bars), strategy deadline (minutes), and session flat (330 minutes from open).
- **Volatility filter**: ATR percentile must be within configured range (prevents trading in extreme or dead volatility).

## Strategy Interaction

- Edge A has priority (checked first in the entry loop)
- Only one position at a time (`sc.AllowMultipleEntriesInSameDirection = 0`)
- Edge A is limited to one trade per day (`orTraded` flag)
- Edge B can take multiple trades per day (within daily limits and cooldown)
