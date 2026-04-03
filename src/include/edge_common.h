#pragma once
// ============================================================================
// edge_common.h -- Persistent State Constants & Shared Types
// EdgeComposite V2.5 | MNQ Intraday Trading System
// ============================================================================
#include "sierrachart.h"
#include <cfloat>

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
// Persistent State Struct -- bundles all persistent variable references
// ============================================================================
struct EdgePersistentState
{
    // Integer state
    int &dailyTrades, &currentDay, &orComplete, &orDir, &orTraded;
    int &lastExit, &entryBar, &maxHold, &deadlineMins, &activeEdge;
    int &inPos, &sessStartIdx, &beTriggered, &diagDay, &entryQty;
    // Float state
    float &dailyPnL, &orHigh, &orLow, &entryPrice, &stopPrice;
    float &targetPrice, &trailWM, &prevClose, &entryATR;
};

inline EdgePersistentState BindPersistentState(SCStudyInterfaceRef sc)
{
    return EdgePersistentState{
        sc.GetPersistentInt(PID_DAILY_TRADES),
        sc.GetPersistentInt(PID_CURRENT_DAY),
        sc.GetPersistentInt(PID_OR_COMPLETE),
        sc.GetPersistentInt(PID_OR_DIRECTION),
        sc.GetPersistentInt(PID_OR_TRADED),
        sc.GetPersistentInt(PID_LAST_EXIT_BAR),
        sc.GetPersistentInt(PID_ENTRY_BAR),
        sc.GetPersistentInt(PID_MAX_HOLD_BARS),
        sc.GetPersistentInt(PID_DEADLINE_MINS),
        sc.GetPersistentInt(PID_ACTIVE_EDGE),
        sc.GetPersistentInt(PID_IN_POSITION),
        sc.GetPersistentInt(PID_SESSION_START_IDX),
        sc.GetPersistentInt(PID_BE_TRIGGERED),
        sc.GetPersistentInt(PID_DIAG_DAY),
        sc.GetPersistentInt(PID_ENTRY_QTY),
        sc.GetPersistentFloat(PFD_DAILY_PNL),
        sc.GetPersistentFloat(PFD_OR_HIGH),
        sc.GetPersistentFloat(PFD_OR_LOW),
        sc.GetPersistentFloat(PFD_ENTRY_PRICE),
        sc.GetPersistentFloat(PFD_STOP_PRICE),
        sc.GetPersistentFloat(PFD_TARGET_PRICE),
        sc.GetPersistentFloat(PFD_TRAIL_WATERMARK),
        sc.GetPersistentFloat(PFD_PREV_DAY_CLOSE),
        sc.GetPersistentFloat(PFD_ENTRY_ATR)
    };
}

// Reset all persistent state (called on full recalculation, index 0)
inline void ResetPersistentState(EdgePersistentState& st)
{
    st.dailyTrades=0; st.dailyPnL=0; st.currentDay=0;
    st.orHigh=0; st.orLow=FLT_MAX; st.orComplete=0; st.orDir=0; st.orTraded=0;
    st.lastExit=-999; st.entryBar=0; st.maxHold=0; st.deadlineMins=0;
    st.activeEdge=0; st.inPos=0; st.entryQty=0;
    st.entryPrice=0; st.stopPrice=0; st.targetPrice=0;
    st.sessStartIdx=0; st.beTriggered=0; st.trailWM=0;
    st.prevClose=0; st.entryATR=0; st.diagDay=0;
}

// Clear position-related state (reused in exits and day resets)
inline void ClearPositionState(EdgePersistentState& st)
{
    st.inPos = 0; st.activeEdge = 0; st.entryQty = 0;
    st.entryPrice = 0; st.stopPrice = 0; st.targetPrice = 0;
    st.beTriggered = 0; st.trailWM = 0; st.entryATR = 0;
}
