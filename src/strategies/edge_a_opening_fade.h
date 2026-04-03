#pragma once
// ============================================================================
// edge_a_opening_fade.h -- Edge A: Opening Range Fade Strategy
// EdgeComposite V2.5 | MNQ Intraday Trading System
// ============================================================================
// Fades opening range breakouts during the first hour of trading.
// Setup: OR forms in first 15 minutes, then fade the directional bias.
// Filters: Minimum range (ATR multiple), overnight gap alignment.
// ============================================================================
#include "sierrachart.h"
#include "../include/edge_common.h"
#include "../include/edge_risk.h"

// Track opening range accumulation (call every bar during OR window).
// Updates orHigh/orLow during first 15 minutes from session open.
static void TrackOpeningRange(SCStudyInterfaceRef sc, EdgePersistentState& st,
                              int minsFromOpen, int idx)
{
    if (minsFromOpen >= 0 && minsFromOpen < 15) {
        float H = sc.BaseData[SC_HIGH][idx];
        float L = sc.BaseData[SC_LOW][idx];
        if (H > st.orHigh) st.orHigh = H;
        if (L < st.orLow) st.orLow = L;
    }
}

// Finalize opening range once the 15-minute window closes.
// Sets orComplete, orDir, and backfills OR overlay subgraphs.
static void FinalizeOpeningRange(SCStudyInterfaceRef sc, EdgePersistentState& st,
                                 int minsFromOpen, float close, int dayInt,
                                 SCSubgraphRef SubORH, SCSubgraphRef SubORL)
{
    if (minsFromOpen >= 15 && st.orComplete == 0 && st.orHigh > 0) {
        st.orComplete = 1;
        float orMid = (st.orHigh + st.orLow) / 2.0f;
        st.orDir = close > orMid ? 1 : (close < orMid ? -1 : 0);

        // Backfill OR lines to session start
        int sessStartMins = GetSessionStartMins(sc);
        for (int i = sc.Index; i >= st.sessStartIdx; i--) {
            SCDateTime dt = sc.BaseDateTimeIn[i];
            int mfo = (dt.GetHour()*60 + dt.GetMinute()) - sessStartMins;
            if (mfo < 0) mfo += 1440;
            if (dt.GetDate() != dayInt || mfo < 0) break;
            SubORH[i] = st.orHigh; SubORL[i] = st.orLow;
        }
    }

    // Extend OR overlay through the trading window
    if (st.orComplete && minsFromOpen >= 15 && minsFromOpen <= 120) {
        SubORH[sc.Index] = st.orHigh;
        SubORL[sc.Index] = st.orLow;
    }
}

// Attempt Edge A entry: fade the opening range direction.
// Returns true if a trade was entered.
static bool TryEdgeA_Entry(SCStudyInterfaceRef sc, EdgePersistentState& st,
                           float atr, float close, float vwap, float equity,
                           int minsFromOpen,
                           SCInputRef InEdgeA_MinR, SCInputRef InEdgeA_Stop,
                           SCInputRef InEdgeA_Tgt, SCInputRef InEdgeA_MaxHold,
                           SCInputRef InOvernightFilter, SCInputRef InRiskPct,
                           SCSubgraphRef SubBuySig, SCSubgraphRef SubSellSig)
{
    if (!st.orComplete || st.orTraded) return false;

    float orRange = st.orHigh - st.orLow;
    float minR = atr * InEdgeA_MinR.GetFloat();
    if (minsFromOpen < 15 || minsFromOpen >= 60 || orRange < minR || st.orDir == 0)
        return false;

    // Overnight filter
    bool skip = false;
    if (InOvernightFilter.GetYesNo() && st.prevClose > 0) {
        float orMid = (st.orHigh + st.orLow) / 2.0f;
        float overnight = orMid - st.prevClose;
        if ((st.orDir == 1 && overnight <= 0) || (st.orDir == -1 && overnight >= 0))
            skip = true;
    }

    if (skip) {
        st.orTraded = 1;
        return false;
    }

    // Calculate stop and target distances
    float stopD = atr * InEdgeA_Stop.GetFloat();
    float tgtD = atr * InEdgeA_Tgt.GetFloat();
    if (st.orDir == 1) { float vd = close - vwap; if (vd > tgtD) tgtD = vd; }
    else               { float vd = vwap - close; if (vd > tgtD) tgtD = vd; }
    if (tgtD < atr * 0.5f) tgtD = atr * InEdgeA_Tgt.GetFloat();

    int stopT = (int)(stopD / sc.TickSize);
    int tgtT  = (int)(tgtD / sc.TickSize);
    int qty = CalcPositionSize(equity, InRiskPct.GetFloat(), stopT,
                               sc.TickSize, sc.CurrencyValuePerTick,
                               sc.MaximumPositionAllowed);

    s_SCNewOrder ord;
    ord.OrderQuantity = qty;
    ord.OrderType = SCT_ORDERTYPE_MARKET;
    ord.Stop1Offset = stopT;
    ord.Target1Offset = tgtT;
    ord.OCOGroup1Quantity = qty;

    if (st.orDir == 1) {
        sc.SellEntry(ord);
        SubSellSig[sc.Index] = sc.BaseData[SC_HIGH][sc.Index];
        sc.SetAlert(2, "Sell A");
        st.inPos = -1; st.entryPrice = close;
        st.stopPrice = close + stopT * sc.TickSize;
        st.targetPrice = close - tgtT * sc.TickSize;
    } else {
        sc.BuyEntry(ord);
        SubBuySig[sc.Index] = sc.BaseData[SC_LOW][sc.Index];
        sc.SetAlert(1, "Buy A");
        st.inPos = 1; st.entryPrice = close;
        st.stopPrice = close - stopT * sc.TickSize;
        st.targetPrice = close + tgtT * sc.TickSize;
    }

    st.entryATR = atr; st.beTriggered = 0; st.trailWM = 0; st.entryQty = qty;
    st.orTraded = 1; st.dailyTrades++;
    st.entryBar = sc.Index; st.maxHold = InEdgeA_MaxHold.GetInt();
    st.deadlineMins = 120; st.activeEdge = 1;

    return true;
}
