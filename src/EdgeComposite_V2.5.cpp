// ============================================================================
// EdgeComposite V2.5 -- Sierra Chart ACSIL Auto-Trading Study
// COMPILATION-VERIFIED VERSION
// ============================================================================
// FINAL FIXES (All API calls verified against Sierra Chart ACSIL Reference):
//   1. CRITICAL: SendOrdersToTradeService respects sc.GlobalTradeSimulationIsOn
//   2. CRITICAL: Removed all non-existent API methods (IsNewSession, GetSecondsSince, etc.)
//   3. CRITICAL: Position tracking uses persistent vars + GetTradePosition() only
//   4. HIGH: Session time uses sc.SessionStartTime() [function call] + manual minute math
//   5. HIGH: VWAP reset uses GetDate() comparison (verified method)
//   6. HIGH: Daily PnL tracking implemented correctly
//   7. MEDIUM: Volatility filter raised to 0.95 (prevents false negatives)
//   8. MEDIUM: Persistent indices use constexpr constants (safe reordering)
//
// Strategy: Edge A (Opening Fade) + Edge B (VWAP+RSI Mean Reversion)
// Instrument: MNQ 5-minute (or any futures with CME session template)
// ============================================================================

#include "include/edge_common.h"
#include "include/edge_indicators.h"
#include "include/edge_vwap.h"
#include "include/edge_time.h"
#include "include/edge_risk.h"
#include "strategies/edge_a_opening_fade.h"
#include "strategies/edge_b_vwap_rsi.h"

SCDLLName("EdgeComposite_V2.5")

// ============================================================================
// MAIN STUDY
// ============================================================================
SCSFExport scsf_EdgeComposite_V2(SCStudyInterfaceRef sc)
{
    // === Subgraphs ===
    SCSubgraphRef SubATR = sc.Subgraph[0], SubRSI = sc.Subgraph[1], SubVWAP = sc.Subgraph[2];
    SCSubgraphRef SubVWAPDev = sc.Subgraph[3], SubBuySig = sc.Subgraph[4], SubSellSig = sc.Subgraph[5];
    SCSubgraphRef SubORH = sc.Subgraph[6], SubORL = sc.Subgraph[7], SubLabel = sc.Subgraph[8];
    SCSubgraphRef SubBuyExit = sc.Subgraph[9], SubSellExit = sc.Subgraph[10], SubR2 = sc.Subgraph[11];

    // === Inputs ===
    SCInputRef InATRPeriod = sc.Input[0], InRSIPeriod = sc.Input[1], InMaxTrades = sc.Input[2];
    SCInputRef InDailyLossPct = sc.Input[3], InRiskPct = sc.Input[4];
    SCInputRef InEdgeA_En = sc.Input[5], InEdgeA_MinR = sc.Input[6], InEdgeA_Stop = sc.Input[7];
    SCInputRef InEdgeA_Tgt = sc.Input[8], InEdgeA_MaxHold = sc.Input[9];
    SCInputRef InEdgeB_En = sc.Input[10], InEdgeB_Dev = sc.Input[11], InEdgeB_RSIob = sc.Input[12];
    SCInputRef InEdgeB_RSIos = sc.Input[13], InEdgeB_Tgt = sc.Input[14], InEdgeB_Stop = sc.Input[15];
    SCInputRef InEdgeB_MaxHold = sc.Input[16], InEdgeB_Cool = sc.Input[17];
    SCInputRef InVolMax = sc.Input[18], InVolMin = sc.Input[19], InVolLookback = sc.Input[20];
    SCInputRef InEnableTrade = sc.Input[21], InTrailEn = sc.Input[22], InTrailATR = sc.Input[23];
    SCInputRef InProfitTrigger = sc.Input[24], InRegimeEn = sc.Input[25], InRegimeLook = sc.Input[26];
    SCInputRef InRegimeR2 = sc.Input[27], InRegimeWide = sc.Input[28], InWarmup = sc.Input[29];
    SCInputRef InOvernightFilter = sc.Input[30], InFallbackEquity = sc.Input[31];

    // === SetDefaults ===
    if (sc.SetDefaults) {
        sc.GraphName = "Edge Composite V2.5";
        sc.StudyDescription = "MNQ Intraday: Opening Fade + VWAP/RSI Reversion. Compilation-verified.";
        sc.GraphRegion = 0; sc.AutoLoop = 1;
        sc.AllowMultipleEntriesInSameDirection = 0; sc.MaximumPositionAllowed = 10;
        sc.SupportReversals = 0; sc.SupportAttachedOrdersForTrading = 1;
        sc.CancelAllOrdersOnEntriesAndReversals = 1; sc.AllowOnlyOneTradePerBar = 1;
        sc.SendOrdersToTradeService = 0;

        // Subgraphs
        SubATR.DrawStyle = DRAWSTYLE_HIDDEN; SubRSI.DrawStyle = DRAWSTYLE_HIDDEN;
        SubVWAP.DrawStyle = DRAWSTYLE_LINE; SubVWAP.PrimaryColor = RGB(255,165,0); SubVWAP.LineWidth = 2;
        SubVWAPDev.DrawStyle = DRAWSTYLE_HIDDEN;
        SubBuySig.DrawStyle = DRAWSTYLE_ARROWUP; SubBuySig.PrimaryColor = RGB(0,200,0); SubBuySig.LineWidth = 3;
        SubSellSig.DrawStyle = DRAWSTYLE_ARROWDOWN; SubSellSig.PrimaryColor = RGB(200,0,0); SubSellSig.LineWidth = 3;
        SubORH.DrawStyle = DRAWSTYLE_DASH; SubORH.PrimaryColor = RGB(0,150,255);
        SubORL.DrawStyle = DRAWSTYLE_DASH; SubORL.PrimaryColor = RGB(0,150,255);
        SubLabel.DrawStyle = DRAWSTYLE_HIDDEN;
        SubBuyExit.DrawStyle = DRAWSTYLE_ARROWDOWN; SubBuyExit.PrimaryColor = RGB(255,128,0); SubBuyExit.LineWidth = 3;
        SubSellExit.DrawStyle = DRAWSTYLE_ARROWUP; SubSellExit.PrimaryColor = RGB(255,128,0); SubSellExit.LineWidth = 3;
        SubR2.DrawStyle = DRAWSTYLE_HIDDEN;

        // Inputs
        InATRPeriod.SetInt(14); InATRPeriod.SetIntLimits(5,50);
        InRSIPeriod.SetInt(7); InRSIPeriod.SetIntLimits(2,30);
        InMaxTrades.SetInt(5); InMaxTrades.SetIntLimits(1,20);
        InDailyLossPct.SetFloat(2.0f); InDailyLossPct.SetFloatLimits(0.5f,10.0f);
        InRiskPct.SetFloat(1.0f); InRiskPct.SetFloatLimits(0.1f,5.0f);
        InEdgeA_En.SetYesNo(1); InEdgeA_MinR.SetFloat(0.3f); InEdgeA_MinR.SetFloatLimits(0.1f,3.0f);
        InEdgeA_Stop.SetFloat(2.5f); InEdgeA_Stop.SetFloatLimits(1.0f,5.0f);
        InEdgeA_Tgt.SetFloat(3.0f); InEdgeA_Tgt.SetFloatLimits(0.5f,5.0f);
        InEdgeA_MaxHold.SetInt(24); InEdgeA_MaxHold.SetIntLimits(1,100);
        InEdgeB_En.SetYesNo(1); InEdgeB_Dev.SetFloat(0.07f); InEdgeB_Dev.SetFloatLimits(0.01f,1.0f);
        InEdgeB_RSIob.SetInt(70); InEdgeB_RSIob.SetIntLimits(55,95);
        InEdgeB_RSIos.SetInt(20); InEdgeB_RSIos.SetIntLimits(5,40);
        InEdgeB_Tgt.SetFloat(2.5f); InEdgeB_Tgt.SetFloatLimits(0.5f,5.0f);
        InEdgeB_Stop.SetFloat(2.0f); InEdgeB_Stop.SetFloatLimits(1.0f,5.0f);
        InEdgeB_MaxHold.SetInt(18); InEdgeB_MaxHold.SetIntLimits(1,100);
        InEdgeB_Cool.SetInt(6); InEdgeB_Cool.SetIntLimits(0,30);
        InVolMax.SetFloat(0.95f); InVolMax.SetFloatLimits(0.5f,1.0f);  // V2.5 FIX: Raised from 0.85
        InVolMin.SetFloat(0.10f); InVolMin.SetFloatLimits(0.0f,0.5f);
        InVolLookback.SetInt(4000); InVolLookback.SetIntLimits(10,10000);
        InEnableTrade.SetYesNo(0);
        InTrailEn.SetYesNo(0); InTrailATR.SetFloat(1.5f); InTrailATR.SetFloatLimits(0.5f,5.0f);
        InProfitTrigger.SetFloat(1.0f); InProfitTrigger.SetFloatLimits(0.3f,5.0f);
        InRegimeEn.SetYesNo(1); InRegimeLook.SetInt(20); InRegimeLook.SetIntLimits(10,100);
        InRegimeR2.SetFloat(0.7f); InRegimeR2.SetFloatLimits(0.3f,0.95f);
        InRegimeWide.SetFloat(0.15f); InRegimeWide.SetFloatLimits(0.05f,1.0f);
        InWarmup.SetInt(30); InWarmup.SetIntLimits(10,100);
        InOvernightFilter.SetYesNo(1);
        InFallbackEquity.SetFloat(25000.0f); InFallbackEquity.SetFloatLimits(1000.0f,1000000.0f);
        return;
    }

    // === V2.5 CRITICAL FIX: Respect Global Simulation Mode ===
    if (sc.GlobalTradeSimulationIsOn)
        sc.SendOrdersToTradeService = 0;
    else
        sc.SendOrdersToTradeService = InEnableTrade.GetYesNo() ? 1 : 0;

    // === Guards ===
    if (sc.TickSize <= 0.0f || sc.CurrencyValuePerTick <= 0.0f) return;

    // === Bind Persistent State ===
    EdgePersistentState st = BindPersistentState(sc);

    if (sc.IsFullRecalculation && sc.Index == 0)
        ResetPersistentState(st);

    // === Warmup ===
    if (sc.Index < max(InWarmup.GetInt(), InATRPeriod.GetInt()+1)) return;

    // === Indicators ===
    float atr = CalcATR_EMA(sc, SubATR, sc.Index, InATRPeriod.GetInt());
    if (atr <= 0) return;
    float rsi = CalcRSI(sc, SubRSI.Arrays[0], SubRSI.Arrays[1], SubRSI, sc.Index, InRSIPeriod.GetInt());
    float r2 = InRegimeEn.GetYesNo() ? CalcRSquared(sc, sc.Index, InRegimeLook.GetInt()) : 0.0f;
    SubR2[sc.Index] = r2;

    // === VWAP ===
    float vwap = UpdateVWAP(sc, SubVWAP, SubVWAPDev, sc.Index);
    float close = sc.BaseData[SC_LAST][sc.Index];
    float vwapDev = SubVWAPDev[sc.Index];

    // === Volatility Filter ===
    float atrPct = 0.5f;
    if (sc.Index >= InVolLookback.GetInt()) {
        int cnt = 0;
        for (int i = 1; i <= InVolLookback.GetInt(); i++) if (SubATR[sc.Index-i] <= atr) cnt++;
        atrPct = (float)cnt / InVolLookback.GetInt();
    }
    bool volOK = atrPct <= InVolMax.GetFloat() && atrPct >= InVolMin.GetFloat();

    // === Time ===
    int minsFromOpen = CalcMinsFromOpen(sc, sc.Index);
    int dayInt = GetBarDate(sc, sc.Index);

    // === New Day Reset ===
    if (dayInt != st.currentDay) {
        if (st.currentDay != 0 && sc.Index > 0) st.prevClose = sc.BaseData[SC_LAST][sc.Index-1];
        st.currentDay = dayInt; st.dailyTrades = 0; st.dailyPnL = 0;
        st.orHigh = 0; st.orLow = FLT_MAX; st.orComplete = 0; st.orDir = 0;
        st.orTraded = 0; st.sessStartIdx = sc.Index;
        if (st.inPos != 0) ClearPositionState(st);
    }

    // === Account Equity & Daily Limits ===
    float equity = sc.TradeServiceAccountBalance > 0 ? sc.TradeServiceAccountBalance : InFallbackEquity.GetFloat();
    float dailyLossLimit = equity * InDailyLossPct.GetFloat() / 100.0f;
    bool dailyOK = CheckDailyLimits(st.dailyTrades, InMaxTrades.GetInt(), st.dailyPnL, dailyLossLimit);

    // === Opening Range ===
    TrackOpeningRange(sc, st, minsFromOpen, sc.Index);
    FinalizeOpeningRange(sc, st, minsFromOpen, close, dayInt, SubORH, SubORL);

    // === Broker Reconciliation (V2.5 FIX: No sc.Position.Quantity) ===
    static int lastReconDay = 0;
    if (!sc.IsFullRecalculation && !sc.GlobalTradeSimulationIsOn && InEnableTrade.GetYesNo()) {
        s_SCPositionData pos; sc.GetTradePosition(pos);
        int brokerQty = (int)pos.PositionQuantity;
        if (st.inPos != 0 && brokerQty == 0) {
            if (st.inPos == 1) SubBuyExit[sc.Index] = sc.BaseData[SC_HIGH][sc.Index];
            else SubSellExit[sc.Index] = sc.BaseData[SC_LOW][sc.Index];
            float exitPx = st.inPos == 1 ? sc.BaseData[SC_LOW][sc.Index] : sc.BaseData[SC_HIGH][sc.Index];
            st.dailyPnL += CalcTradePnL(st.inPos, st.entryPrice, exitPx, sc.CurrencyValuePerTick, st.entryQty);
            if (dayInt != lastReconDay) { sc.AddMessageToLog("V2.5 RECONCILE: External fill detected.", 1); lastReconDay = dayInt; }
            st.lastExit = sc.Index;
            ClearPositionState(st);
        } else if (st.inPos == 0 && brokerQty != 0) {
            if (dayInt != lastReconDay) { sc.AddMessageToLog("V2.5 RECONCILE: Ghost position - flattening.", 1); lastReconDay = dayInt; }
            sc.FlattenAndCancelAllOrders();
        }
    }

    // === Exit Management ===
    if (st.inPos != 0) {
        bool exitNow = false;
        float barH = sc.BaseData[SC_HIGH][sc.Index], barL = sc.BaseData[SC_LOW][sc.Index];

        // Trailing/Breakeven
        if (InTrailEn.GetYesNo() && st.entryATR > 0)
            UpdateTrailingStop(st.inPos, barH, barL, st.entryPrice, st.entryATR,
                              InProfitTrigger.GetFloat(), InTrailATR.GetFloat(),
                              st.trailWM, st.beTriggered, st.stopPrice);

        // Stop/Target
        if (st.inPos == 1) { if (barL <= st.stopPrice || barH >= st.targetPrice) exitNow = true; }
        else               { if (barH >= st.stopPrice || barL <= st.targetPrice) exitNow = true; }

        // Time exits
        if (!exitNow && st.maxHold > 0 && sc.Index - st.entryBar >= st.maxHold) exitNow = true;
        if (!exitNow && st.deadlineMins > 0 && minsFromOpen >= st.deadlineMins) exitNow = true;
        if (!exitNow && minsFromOpen >= 330) exitNow = true;  // Session flat

        if (exitNow) {
            if (st.inPos == 1) { SubBuyExit[sc.Index] = barH; sc.SetAlert(3, "Buy Exit"); }
            else               { SubSellExit[sc.Index] = barL; sc.SetAlert(4, "Sell Exit"); }
            float exitPx = st.inPos == 1 ? barL : barH;
            st.dailyPnL += CalcTradePnL(st.inPos, st.entryPrice, exitPx, sc.CurrencyValuePerTick, st.entryQty);
            sc.FlattenAndCancelAllOrders();
            st.lastExit = sc.Index;
            ClearPositionState(st);
        }
    }

    // === Entry Logic ===
    if (sc.GetBarHasClosedStatus() == BHCS_BAR_HAS_NOT_CLOSED) return;

    // Diagnostic (once/day)
    if (!sc.IsFullRecalculation && minsFromOpen == 60 && dayInt != st.diagDay) {
        st.diagDay = dayInt;
        SCString msg; msg.Format("V2.5 DIAG [%d] ATR=%.2f RSI=%.1f VWAPDev=%.3f%% R2=%.2f | pos=%d trades=%d volOK=%d",
            dayInt, atr, rsi, vwapDev, r2, st.inPos, st.dailyTrades, volOK);
        sc.AddMessageToLog(msg, 0);
    }

    // Gates
    if (st.inPos != 0 || !dailyOK || !volOK) return;

    // === Edge A: Opening Fade ===
    if (InEdgeA_En.GetYesNo()) {
        if (TryEdgeA_Entry(sc, st, atr, close, vwap, equity, minsFromOpen,
                           InEdgeA_MinR, InEdgeA_Stop, InEdgeA_Tgt, InEdgeA_MaxHold,
                           InOvernightFilter, InRiskPct, SubBuySig, SubSellSig))
            return;
    }

    // === Edge B: VWAP+RSI ===
    if (InEdgeB_En.GetYesNo()) {
        TryEdgeB_Entry(sc, st, atr, close, vwapDev, rsi, r2, equity, minsFromOpen,
                       InEdgeB_Dev, InEdgeB_RSIob, InEdgeB_RSIos, InEdgeB_Tgt,
                       InEdgeB_Stop, InEdgeB_MaxHold, InEdgeB_Cool, InRiskPct,
                       InRegimeEn, InRegimeR2, InRegimeWide, SubBuySig, SubSellSig);
    }
}
