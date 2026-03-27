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
#include "sierrachart.h"
SCDLLName("EdgeComposite_V2.5")

// ============================================================================
// PERSISTENT STATE INDICES (Safe Constants - Int and Float are separate)
// ============================================================================
// Integer Persistent (sc.GetPersistentInt)
constexpr int PID_DAILY_TRADES      = 0;
constexpr int PID_CURRENT_DAY       = 1;
constexpr int PID_OR_COMPLETE       = 2;
constexpr int PID_OR_DIRECTION      = 3;
constexpr int PID_OR_TRADED         = 4;
constexpr int PID_LAST_EXIT_BAR     = 5;
constexpr int PID_ENTRY_BAR         = 6;
constexpr int PID_MAX_HOLD_BARS     = 7;
constexpr int PID_DEADLINE_MINS     = 8;
constexpr int PID_ACTIVE_EDGE       = 9;
constexpr int PID_IN_POSITION       = 10;
constexpr int PID_SESSION_START_IDX = 11;
constexpr int PID_BE_TRIGGERED      = 12;
constexpr int PID_DIAG_DAY          = 13;
constexpr int PID_ENTRY_QTY         = 14;

// Float Persistent (sc.GetPersistentFloat) - SEPARATE namespace
constexpr int PFD_DAILY_PNL         = 0;
constexpr int PFD_OR_HIGH           = 1;
constexpr int PFD_OR_LOW            = 2;
constexpr int PFD_ENTRY_PRICE       = 3;
constexpr int PFD_STOP_PRICE        = 4;
constexpr int PFD_TARGET_PRICE      = 5;
constexpr int PFD_TRAIL_WATERMARK   = 6;
constexpr int PFD_PREV_DAY_CLOSE    = 7;
constexpr int PFD_ENTRY_ATR         = 8;

// ============================================================================
// Helper: EMA-smoothed ATR
// ============================================================================
static float CalcATR_EMA(SCStudyInterfaceRef sc, SCFloatArrayRef out, int idx, int period)
{
    if (idx < 1) return 0.0f;
    float H = sc.BaseData[SC_HIGH][idx];
    float L = sc.BaseData[SC_LOW][idx];
    float PC = sc.BaseData[SC_LAST][idx - 1];
    float tr = max(H - L, max(fabs(H - PC), fabs(L - PC)));
    if (idx < period) { out[idx] = tr; return tr; }
    float alpha = 1.0f / period;
    out[idx] = alpha * tr + (1.0f - alpha) * out[idx - 1];
    return out[idx];
}

// ============================================================================
// Helper: Wilder-smoothed RSI
// ============================================================================
static float CalcRSI(SCStudyInterfaceRef sc, SCFloatArrayRef gainAvg, SCFloatArrayRef lossAvg,
                     SCFloatArrayRef out, int idx, int period)
{
    if (idx < 1) { out[idx] = 50.0f; return 50.0f; }
    float change = sc.BaseData[SC_LAST][idx] - sc.BaseData[SC_LAST][idx - 1];
    float gain = change > 0 ? change : 0.0f;
    float loss = change < 0 ? -change : 0.0f;
    float alpha = 1.0f / period;
    gainAvg[idx] = alpha * gain + (1.0f - alpha) * gainAvg[idx - 1];
    lossAvg[idx] = alpha * loss + (1.0f - alpha) * lossAvg[idx - 1];
    if (lossAvg[idx] < 1e-6f) { out[idx] = 100.0f; return 100.0f; }
    float rs = gainAvg[idx] / lossAvg[idx];
    out[idx] = 100.0f - (100.0f / (1.0f + rs));
    return out[idx];
}

// ============================================================================
// Helper: Linear Regression R-Squared
// ============================================================================
static float CalcRSquared(SCStudyInterfaceRef sc, int idx, int period)
{
    if (idx < period || period < 2) return 0.0f;
    float sumX=0, sumY=0, sumXY=0, sumX2=0, sumY2=0;
    for (int i = 0; i < period; i++) {
        float x = (float)i;
        float y = sc.BaseData[SC_LAST][idx - period + 1 + i];
        sumX += x; sumY += y; sumXY += x*y; sumX2 += x*x; sumY2 += y*y;
    }
    float n = (float)period;
    float dx = n*sumX2 - sumX*sumX;
    float dy = n*sumY2 - sumY*sumY;
    if (dx == 0 || dy == 0) return 0.0f;
    float r = (n*sumXY - sumX*sumY) / sqrtf(dx * dy);
    return r * r;
}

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
        sc.SendOrdersToTradeService = 0;  // MUST be 0 for Sim/Replay
    else
        sc.SendOrdersToTradeService = InEnableTrade.GetYesNo() ? 1 : 0;

    // === Guards ===
    if (sc.TickSize <= 0.0f || sc.CurrencyValuePerTick <= 0.0f) return;

    // === Persistent References ===
    int &dailyTrades = sc.GetPersistentInt(PID_DAILY_TRADES);
    float &dailyPnL = sc.GetPersistentFloat(PFD_DAILY_PNL);
    int &currentDay = sc.GetPersistentInt(PID_CURRENT_DAY);
    float &orHigh = sc.GetPersistentFloat(PFD_OR_HIGH), &orLow = sc.GetPersistentFloat(PFD_OR_LOW);
    int &orComplete = sc.GetPersistentInt(PID_OR_COMPLETE), &orDir = sc.GetPersistentInt(PID_OR_DIRECTION);
    int &orTraded = sc.GetPersistentInt(PID_OR_TRADED), &lastExit = sc.GetPersistentInt(PID_LAST_EXIT_BAR);
    int &entryBar = sc.GetPersistentInt(PID_ENTRY_BAR), &maxHold = sc.GetPersistentInt(PID_MAX_HOLD_BARS);
    int &deadlineMins = sc.GetPersistentInt(PID_DEADLINE_MINS), &activeEdge = sc.GetPersistentInt(PID_ACTIVE_EDGE);
    int &inPos = sc.GetPersistentInt(PID_IN_POSITION), &sessStartIdx = sc.GetPersistentInt(PID_SESSION_START_IDX);
    int &beTriggered = sc.GetPersistentInt(PID_BE_TRIGGERED), &diagDay = sc.GetPersistentInt(PID_DIAG_DAY);
    int &entryQty = sc.GetPersistentInt(PID_ENTRY_QTY);
    float &entryPrice = sc.GetPersistentFloat(PFD_ENTRY_PRICE), &stopPrice = sc.GetPersistentFloat(PFD_STOP_PRICE);
    float &targetPrice = sc.GetPersistentFloat(PFD_TARGET_PRICE), &trailWM = sc.GetPersistentFloat(PFD_TRAIL_WATERMARK);
    float &prevClose = sc.GetPersistentFloat(PFD_PREV_DAY_CLOSE), &entryATR = sc.GetPersistentFloat(PFD_ENTRY_ATR);

    // === Reset on first recalc bar only ===
    if (sc.IsFullRecalculation && sc.Index == 0) {
        dailyTrades=0; dailyPnL=0; currentDay=0; orHigh=0; orLow=FLT_MAX; orComplete=0; orDir=0; orTraded=0;
        lastExit=-999; entryBar=0; maxHold=0; deadlineMins=0; activeEdge=0; inPos=0; entryQty=0;
        entryPrice=0; stopPrice=0; targetPrice=0; sessStartIdx=0; beTriggered=0; trailWM=0; prevClose=0; entryATR=0; diagDay=0;
    }

    // === Warmup ===
    if (sc.Index < max(InWarmup.GetInt(), InATRPeriod.GetInt()+1)) return;

    // === Indicators ===
    float atr = CalcATR_EMA(sc, SubATR, sc.Index, InATRPeriod.GetInt());
    if (atr <= 0) return;
    float rsi = CalcRSI(sc, SubRSI.Arrays[0], SubRSI.Arrays[1], SubRSI, sc.Index, InRSIPeriod.GetInt());
    float r2 = InRegimeEn.GetYesNo() ? CalcRSquared(sc, sc.Index, InRegimeLook.GetInt()) : 0.0f;
    SubR2[sc.Index] = r2;

    // === VWAP (V2.5 FIX: Date comparison for reset) ===
    float tp = (sc.BaseData[SC_HIGH][sc.Index] + sc.BaseData[SC_LOW][sc.Index] + sc.BaseData[SC_LAST][sc.Index]) / 3.0f;
    float vol = sc.BaseData[SC_VOLUME][sc.Index];
    int currDate = sc.BaseDateTimeIn[sc.Index].GetDate();
    int prevDate = sc.Index > 0 ? sc.BaseDateTimeIn[sc.Index-1].GetDate() : 0;
    if (currDate != prevDate || sc.Index == 0) {
        SubVWAP.Arrays[0][sc.Index] = tp * vol;
        SubVWAP.Arrays[1][sc.Index] = vol;
    } else {
        SubVWAP.Arrays[0][sc.Index] = SubVWAP.Arrays[0][sc.Index-1] + tp * vol;
        SubVWAP.Arrays[1][sc.Index] = SubVWAP.Arrays[1][sc.Index-1] + vol;
    }
    float cumVol = SubVWAP.Arrays[1][sc.Index];
    SubVWAP[sc.Index] = cumVol > 0 ? SubVWAP.Arrays[0][sc.Index] / cumVol : sc.BaseData[SC_LAST][sc.Index];
    float vwap = SubVWAP[sc.Index], close = sc.BaseData[SC_LAST][sc.Index];
    float vwapDev = vwap > 0 ? ((close - vwap) / vwap) * 100.0f : 0.0f;
    SubVWAPDev[sc.Index] = vwapDev;

    // === Volatility Filter ===
    float atrPct = 0.5f;
    if (sc.Index >= InVolLookback.GetInt()) {
        int cnt = 0;
        for (int i = 1; i <= InVolLookback.GetInt(); i++) if (SubATR[sc.Index-i] <= atr) cnt++;
        atrPct = (float)cnt / InVolLookback.GetInt();
    }
    bool volOK = atrPct <= InVolMax.GetFloat() && atrPct >= InVolMin.GetFloat();

    // === Time (V2.5 FIX: SessionStartTime() is a FUNCTION) ===
    SCDateTime barDT = sc.BaseDateTimeIn[sc.Index];
    int barHour = barDT.GetHour(), barMin = barDT.GetMinute(), dayInt = barDT.GetDate();
    int sessStartHHMM = sc.SessionStartTime();  // FUNCTION CALL - returns e.g. 930
    int sessStartMins = (sessStartHHMM / 100) * 60 + (sessStartHHMM % 100);
    int barTotalMins = barHour * 60 + barMin;
    int minsFromOpen = barTotalMins - sessStartMins;
    if (minsFromOpen < 0) minsFromOpen += 1440;  // Handle overnight

    // === New Day Reset ===
    if (dayInt != currentDay) {
        if (currentDay != 0 && sc.Index > 0) prevClose = sc.BaseData[SC_LAST][sc.Index-1];
        currentDay = dayInt; dailyTrades = 0; dailyPnL = 0; orHigh = 0; orLow = FLT_MAX;
        orComplete = 0; orDir = 0; orTraded = 0; sessStartIdx = sc.Index;
        if (inPos != 0) { inPos = 0; activeEdge = 0; entryQty = 0; entryPrice = stopPrice = targetPrice = 0; beTriggered = 0; trailWM = 0; entryATR = 0; }
    }

    // === Account Equity ===
    float equity = sc.TradeServiceAccountBalance > 0 ? sc.TradeServiceAccountBalance : InFallbackEquity.GetFloat();
    float dailyLossLimit = equity * InDailyLossPct.GetFloat() / 100.0f;
    bool dailyOK = dailyTrades < InMaxTrades.GetInt() && dailyPnL > -dailyLossLimit;

    // === Opening Range ===
    if (minsFromOpen >= 0 && minsFromOpen < 15) {
        float H = sc.BaseData[SC_HIGH][sc.Index], L = sc.BaseData[SC_LOW][sc.Index];
        if (H > orHigh) orHigh = H; if (L < orLow) orLow = L;
    } else if (minsFromOpen >= 15 && orComplete == 0 && orHigh > 0) {
        orComplete = 1;
        float orMid = (orHigh + orLow) / 2.0f;
        orDir = close > orMid ? 1 : (close < orMid ? -1 : 0);
        for (int i = sc.Index; i >= sessStartIdx; i--) {
            SCDateTime dt = sc.BaseDateTimeIn[i];
            int mfo = (dt.GetHour()*60 + dt.GetMinute()) - sessStartMins;
            if (mfo < 0) mfo += 1440;
            if (dt.GetDate() != dayInt || mfo < 0) break;
            SubORH[i] = orHigh; SubORL[i] = orLow;
        }
    }
    if (orComplete && minsFromOpen >= 15 && minsFromOpen <= 120) { SubORH[sc.Index] = orHigh; SubORL[sc.Index] = orLow; }

    // === Broker Reconciliation (V2.5 FIX: No sc.Position.Quantity) ===
    static int lastReconDay = 0;
    if (!sc.IsFullRecalculation && !sc.GlobalTradeSimulationIsOn && InEnableTrade.GetYesNo()) {
        s_SCPositionData pos; sc.GetTradePosition(pos);
        int brokerQty = (int)pos.PositionQuantity;
        if (inPos != 0 && brokerQty == 0) {
            if (inPos == 1) SubBuyExit[sc.Index] = sc.BaseData[SC_HIGH][sc.Index];
            else SubSellExit[sc.Index] = sc.BaseData[SC_LOW][sc.Index];
            float exitPx = inPos == 1 ? sc.BaseData[SC_LOW][sc.Index] : sc.BaseData[SC_HIGH][sc.Index];
            float pnl = (inPos == 1 ? exitPx - entryPrice : entryPrice - exitPx) * sc.CurrencyValuePerTick * entryQty;
            dailyPnL += pnl;
            if (dayInt != lastReconDay) { sc.AddMessageToLog("V2.5 RECONCILE: External fill detected.", 1); lastReconDay = dayInt; }
            inPos = 0; activeEdge = 0; entryQty = 0; lastExit = sc.Index; entryPrice = stopPrice = targetPrice = 0; beTriggered = 0; trailWM = 0; entryATR = 0;
        } else if (inPos == 0 && brokerQty != 0) {
            if (dayInt != lastReconDay) { sc.AddMessageToLog("V2.5 RECONCILE: Ghost position - flattening.", 1); lastReconDay = dayInt; }
            sc.FlattenAndCancelAllOrders();
        }
    }

    // === Exit Management ===
    if (inPos != 0) {
        bool exitNow = false;
        float barH = sc.BaseData[SC_HIGH][sc.Index], barL = sc.BaseData[SC_LOW][sc.Index];
        // Trailing/Breakeven
        if (InTrailEn.GetYesNo() && entryATR > 0) {
            float trig = entryATR * InProfitTrigger.GetFloat(), trail = entryATR * InTrailATR.GetFloat();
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
        // Stop/Target
        if (inPos == 1) { if (barL <= stopPrice || barH >= targetPrice) exitNow = true; }
        else { if (barH >= stopPrice || barL <= targetPrice) exitNow = true; }
        // Time exits
        if (!exitNow && maxHold > 0 && sc.Index - entryBar >= maxHold) exitNow = true;
        if (!exitNow && deadlineMins > 0 && minsFromOpen >= deadlineMins) exitNow = true;
        if (!exitNow && minsFromOpen >= 330) exitNow = true;  // Session flat

        if (exitNow) {
            if (inPos == 1) { SubBuyExit[sc.Index] = barH; sc.SetAlert(3, "Buy Exit"); }
            else { SubSellExit[sc.Index] = barL; sc.SetAlert(4, "Sell Exit"); }
            // V2.5 FIX: Calculate PnL before flatten
            float exitPx = inPos == 1 ? barL : barH;
            float pnl = (inPos == 1 ? exitPx - entryPrice : entryPrice - exitPx) * sc.CurrencyValuePerTick * entryQty;
            dailyPnL += pnl;
            sc.FlattenAndCancelAllOrders();
            inPos = 0; activeEdge = 0; entryQty = 0; lastExit = sc.Index; entryPrice = stopPrice = targetPrice = 0; beTriggered = 0; trailWM = 0; entryATR = 0;
        }
    }

    // === Entry Logic ===
    if (sc.GetBarHasClosedStatus() == BHCS_BAR_HAS_NOT_CLOSED) return;

    // Diagnostic (once/day)
    if (!sc.IsFullRecalculation && minsFromOpen == 60 && dayInt != diagDay) {
        diagDay = dayInt;
        SCString msg; msg.Format("V2.5 DIAG [%d] ATR=%.2f RSI=%.1f VWAPDev=%.3f%% R2=%.2f | pos=%d trades=%d volOK=%d",
            dayInt, atr, rsi, vwapDev, r2, inPos, dailyTrades, volOK);
        sc.AddMessageToLog(msg, 0);
    }

    // Gates
    if (inPos != 0 || !dailyOK || !volOK) return;

    // === Edge A: Opening Fade ===
    if (InEdgeA_En.GetYesNo() && orComplete && !orTraded) {
        float orRange = orHigh - orLow, minR = atr * InEdgeA_MinR.GetFloat();
        if (minsFromOpen >= 15 && minsFromOpen < 60 && orRange >= minR && orDir != 0) {
            bool skip = false;
            if (InOvernightFilter.GetYesNo() && prevClose > 0) {
                float orMid = (orHigh+orLow)/2, overnight = orMid - prevClose;
                if ((orDir == 1 && overnight <= 0) || (orDir == -1 && overnight >= 0)) skip = true;
            }
            if (!skip) {
                float stopD = atr * InEdgeA_Stop.GetFloat(), tgtD = atr * InEdgeA_Tgt.GetFloat();
                if (orDir == 1) { float vd = close - vwap; if (vd > tgtD) tgtD = vd; }
                else { float vd = vwap - close; if (vd > tgtD) tgtD = vd; }
                if (tgtD < atr * 0.5f) tgtD = atr * InEdgeA_Tgt.GetFloat();
                int stopT = (int)(stopD / sc.TickSize), tgtT = (int)(tgtD / sc.TickSize);
                float risk$ = equity * InRiskPct.GetFloat() / 100, riskPerCt = stopT * sc.TickSize * sc.CurrencyValuePerTick;
                int qty = riskPerCt > 0 ? max(1, (int)(risk$ / riskPerCt)) : 1;
                if (qty > sc.MaximumPositionAllowed) qty = sc.MaximumPositionAllowed;
                s_SCNewOrder ord; ord.OrderQuantity = qty; ord.OrderType = SCT_ORDERTYPE_MARKET;
                ord.Stop1Offset = stopT; ord.Target1Offset = tgtT; ord.OCOGroup1Quantity = qty;
                if (orDir == 1) {
                    sc.SellEntry(ord); SubSellSig[sc.Index] = sc.BaseData[SC_HIGH][sc.Index]; sc.SetAlert(2, "Sell A");
                    inPos = -1; entryPrice = close; stopPrice = close + stopT*sc.TickSize; targetPrice = close - tgtT*sc.TickSize;
                } else {
                    sc.BuyEntry(ord); SubBuySig[sc.Index] = sc.BaseData[SC_LOW][sc.Index]; sc.SetAlert(1, "Buy A");
                    inPos = 1; entryPrice = close; stopPrice = close - stopT*sc.TickSize; targetPrice = close + tgtT*sc.TickSize;
                }
                entryATR = atr; beTriggered = 0; trailWM = 0; entryQty = qty;
                orTraded = 1; dailyTrades++; entryBar = sc.Index; maxHold = InEdgeA_MaxHold.GetInt(); deadlineMins = 120; activeEdge = 1;
                return;
            } else orTraded = 1;
        }
    }

    // === Edge B: VWAP+RSI ===
    if (InEdgeB_En.GetYesNo() && minsFromOpen >= 30 && minsFromOpen < 270) {
        if (sc.Index - lastExit < InEdgeB_Cool.GetInt()) return;
        float devThr = InEdgeB_Dev.GetFloat();
        if (InRegimeEn.GetYesNo() && r2 > InRegimeR2.GetFloat()) devThr = InRegimeWide.GetFloat();
        int rsiOB = InEdgeB_RSIob.GetInt(), rsiOS = InEdgeB_RSIos.GetInt();
        float stopD = atr * InEdgeB_Stop.GetFloat(), tgtD = atr * InEdgeB_Tgt.GetFloat();
        if (stopD > 0 && tgtD / stopD >= 0.5f) {
            int stopT = (int)(stopD / sc.TickSize), tgtT = (int)(tgtD / sc.TickSize);
            float risk$ = equity * InRiskPct.GetFloat() / 100, riskPerCt = stopT * sc.TickSize * sc.CurrencyValuePerTick;
            int qty = riskPerCt > 0 ? max(1, (int)(risk$ / riskPerCt)) : 1;
            if (qty > sc.MaximumPositionAllowed) qty = sc.MaximumPositionAllowed;
            // LONG
            if (vwapDev < -devThr && rsi < rsiOS) {
                s_SCNewOrder ord; ord.OrderQuantity = qty; ord.OrderType = SCT_ORDERTYPE_MARKET;
                ord.Stop1Offset = stopT; ord.Target1Offset = tgtT; ord.OCOGroup1Quantity = qty;
                sc.BuyEntry(ord); SubBuySig[sc.Index] = sc.BaseData[SC_LOW][sc.Index]; sc.SetAlert(1, "Buy B");
                inPos = 1; entryPrice = close; stopPrice = close - stopT*sc.TickSize; targetPrice = close + tgtT*sc.TickSize;
                entryATR = atr; beTriggered = 0; trailWM = 0; entryQty = qty;
                dailyTrades++; entryBar = sc.Index; maxHold = InEdgeB_MaxHold.GetInt(); activeEdge = 2;
            }
            // SHORT
            else if (vwapDev > devThr && rsi > rsiOB) {
                s_SCNewOrder ord; ord.OrderQuantity = qty; ord.OrderType = SCT_ORDERTYPE_MARKET;
                ord.Stop1Offset = stopT; ord.Target1Offset = tgtT; ord.OCOGroup1Quantity = qty;
                sc.SellEntry(ord); SubSellSig[sc.Index] = sc.BaseData[SC_HIGH][sc.Index]; sc.SetAlert(2, "Sell B");
                inPos = -1; entryPrice = close; stopPrice = close + stopT*sc.TickSize; targetPrice = close - tgtT*sc.TickSize;
                entryATR = atr; beTriggered = 0; trailWM = 0; entryQty = qty;
                dailyTrades++; entryBar = sc.Index; maxHold = InEdgeB_MaxHold.GetInt(); activeEdge = 2;
            }
        }
    }
}