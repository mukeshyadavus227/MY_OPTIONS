#pragma once
// ============================================================================
// edge_time.h -- Session Time Utilities
// EdgeComposite V2.5 | MNQ Intraday Trading System
// ============================================================================
// V2.5 FIX: SessionStartTime() is a FUNCTION CALL, not a member variable.
// ============================================================================
#include "sierrachart.h"

// Calculate minutes elapsed since session open for a given bar index.
// Handles overnight wrap (adds 1440 if result is negative).
static int CalcMinsFromOpen(SCStudyInterfaceRef sc, int idx)
{
    SCDateTime barDT = sc.BaseDateTimeIn[idx];
    int barTotalMins = barDT.GetHour() * 60 + barDT.GetMinute();
    int sessStartHHMM = sc.SessionStartTime();
    int sessStartMins = (sessStartHHMM / 100) * 60 + (sessStartHHMM % 100);
    int minsFromOpen = barTotalMins - sessStartMins;
    if (minsFromOpen < 0) minsFromOpen += 1440;
    return minsFromOpen;
}

// Get the integer date and session start HHMM for a bar.
static int GetBarDate(SCStudyInterfaceRef sc, int idx)
{
    return sc.BaseDateTimeIn[idx].GetDate();
}

// Get the session start time in total minutes (for OR backfill calculations).
static int GetSessionStartMins(SCStudyInterfaceRef sc)
{
    int sessStartHHMM = sc.SessionStartTime();
    return (sessStartHHMM / 100) * 60 + (sessStartHHMM % 100);
}
