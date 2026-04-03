#pragma once
// ============================================================================
// edge_b_vwap_rsi.h -- Edge B: VWAP + RSI Mean Reversion Strategy
// EdgeComposite V2.5 | MNQ Intraday Trading System
// ============================================================================
// Mean reversion off VWAP with RSI extremes confirmation.
// Long when price is below VWAP by deviation threshold AND RSI oversold.
// Short when price is above VWAP by deviation threshold AND RSI overbought.
// Dynamic threshold: widens if R-squared indicates strong trend (regime filter).
// ============================================================================
#include "sierrachart.h"
#include "../include/edge_common.h"
#include "../include/edge_risk.h"

// Attempt Edge B entry: VWAP deviation + RSI extreme.
// Returns true if a trade was entered.
static bool TryEdgeB_Entry(SCStudyInterfaceRef sc, EdgePersistentState& st,
                           float atr, float close, float vwapDev, float rsi, float r2,
                           float equity, int minsFromOpen,
                           SCInputRef InEdgeB_Dev, SCInputRef InEdgeB_RSIob,
                           SCInputRef InEdgeB_RSIos, SCInputRef InEdgeB_Tgt,
                           SCInputRef InEdgeB_Stop, SCInputRef InEdgeB_MaxHold,
                           SCInputRef InEdgeB_Cool, SCInputRef InRiskPct,
                           SCInputRef InRegimeEn, SCInputRef InRegimeR2,
                           SCInputRef InRegimeWide,
                           SCSubgraphRef SubBuySig, SCSubgraphRef SubSellSig)
{
    if (minsFromOpen < 30 || minsFromOpen >= 270) return false;
    if (sc.Index - st.lastExit < InEdgeB_Cool.GetInt()) return false;

    // Determine deviation threshold (widen in strong trends)
    float devThr = InEdgeB_Dev.GetFloat();
    if (InRegimeEn.GetYesNo() && r2 > InRegimeR2.GetFloat())
        devThr = InRegimeWide.GetFloat();

    int rsiOB = InEdgeB_RSIob.GetInt();
    int rsiOS = InEdgeB_RSIos.GetInt();
    float stopD = atr * InEdgeB_Stop.GetFloat();
    float tgtD  = atr * InEdgeB_Tgt.GetFloat();

    if (stopD <= 0 || tgtD / stopD < 0.5f) return false;

    int stopT = (int)(stopD / sc.TickSize);
    int tgtT  = (int)(tgtD / sc.TickSize);
    int qty = CalcPositionSize(equity, InRiskPct.GetFloat(), stopT,
                               sc.TickSize, sc.CurrencyValuePerTick,
                               sc.MaximumPositionAllowed);

    // LONG: price below VWAP + RSI oversold
    if (vwapDev < -devThr && rsi < rsiOS) {
        s_SCNewOrder ord;
        ord.OrderQuantity = qty; ord.OrderType = SCT_ORDERTYPE_MARKET;
        ord.Stop1Offset = stopT; ord.Target1Offset = tgtT; ord.OCOGroup1Quantity = qty;
        sc.BuyEntry(ord);
        SubBuySig[sc.Index] = sc.BaseData[SC_LOW][sc.Index];
        sc.SetAlert(1, "Buy B");
        st.inPos = 1; st.entryPrice = close;
        st.stopPrice = close - stopT * sc.TickSize;
        st.targetPrice = close + tgtT * sc.TickSize;
        st.entryATR = atr; st.beTriggered = 0; st.trailWM = 0; st.entryQty = qty;
        st.dailyTrades++; st.entryBar = sc.Index;
        st.maxHold = InEdgeB_MaxHold.GetInt(); st.activeEdge = 2;
        return true;
    }
    // SHORT: price above VWAP + RSI overbought
    else if (vwapDev > devThr && rsi > rsiOB) {
        s_SCNewOrder ord;
        ord.OrderQuantity = qty; ord.OrderType = SCT_ORDERTYPE_MARKET;
        ord.Stop1Offset = stopT; ord.Target1Offset = tgtT; ord.OCOGroup1Quantity = qty;
        sc.SellEntry(ord);
        SubSellSig[sc.Index] = sc.BaseData[SC_HIGH][sc.Index];
        sc.SetAlert(2, "Sell B");
        st.inPos = -1; st.entryPrice = close;
        st.stopPrice = close + stopT * sc.TickSize;
        st.targetPrice = close - tgtT * sc.TickSize;
        st.entryATR = atr; st.beTriggered = 0; st.trailWM = 0; st.entryQty = qty;
        st.dailyTrades++; st.entryBar = sc.Index;
        st.maxHold = InEdgeB_MaxHold.GetInt(); st.activeEdge = 2;
        return true;
    }

    return false;
}
