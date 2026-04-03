#pragma once
// ============================================================================
// edge_risk.h -- Position Sizing, Daily Limits & Trailing Stop Logic
// EdgeComposite V2.5 | MNQ Intraday Trading System
// ============================================================================
#include "sierrachart.h"
#include "edge_common.h"

// Calculate position size based on risk percentage and stop distance.
// Returns quantity clamped to [1, maxPos].
static int CalcPositionSize(float equity, float riskPct, int stopTicks,
                            float tickSize, float currencyPerTick, int maxPos)
{
    float riskDollars = equity * riskPct / 100.0f;
    float riskPerContract = stopTicks * tickSize * currencyPerTick;
    int qty = riskPerContract > 0 ? max(1, (int)(riskDollars / riskPerContract)) : 1;
    if (qty > maxPos) qty = maxPos;
    return qty;
}

// Check whether daily trade count and PnL limits allow new entries.
static bool CheckDailyLimits(int dailyTrades, int maxTrades, float dailyPnL, float dailyLossLimit)
{
    return dailyTrades < maxTrades && dailyPnL > -dailyLossLimit;
}

// Update trailing stop and breakeven logic for an open position.
// Modifies trailWM, beTriggered, and stopPrice in-place.
static void UpdateTrailingStop(int inPos, float barH, float barL,
                               float entryPrice, float entryATR,
                               float profitTrigger, float trailATRMult,
                               float &trailWM, int &beTriggered, float &stopPrice)
{
    float trig = entryATR * profitTrigger;
    float trail = entryATR * trailATRMult;

    if (inPos == 1) {
        float upnl = barH - entryPrice;
        if (upnl > trailWM) trailWM = upnl;
        if (!beTriggered && upnl >= trig) { beTriggered = 1; stopPrice = entryPrice; }
        if (beTriggered) { float ts = entryPrice + trailWM - trail; if (ts > stopPrice) stopPrice = ts; }
    } else {
        float upnl = entryPrice - barL;
        if (upnl > trailWM) trailWM = upnl;
        if (!beTriggered && upnl >= trig) { beTriggered = 1; stopPrice = entryPrice; }
        if (beTriggered) { float ts = entryPrice - trailWM + trail; if (ts < stopPrice) stopPrice = ts; }
    }
}

// Record PnL for a closed trade.
static float CalcTradePnL(int direction, float entryPrice, float exitPrice,
                          float currencyPerTick, int qty)
{
    return (direction == 1 ? exitPrice - entryPrice : entryPrice - exitPrice)
           * currencyPerTick * qty;
}
