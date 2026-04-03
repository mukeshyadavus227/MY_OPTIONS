#pragma once
// ============================================================================
// edge_vwap.h -- Volume-Weighted Average Price Calculation
// EdgeComposite V2.5 | MNQ Intraday Trading System
// ============================================================================
// Uses SubVWAP.Arrays[0] for cumulative TP*Vol, Arrays[1] for cumulative Vol.
// Resets on date change (V2.5 FIX: uses GetDate() comparison).
// ============================================================================
#include "sierrachart.h"

// Calculate VWAP for current bar. Returns VWAP value.
// Stores cumulative data in SubVWAP.Arrays[0] (tpvol) and Arrays[1] (vol).
static float UpdateVWAP(SCStudyInterfaceRef sc, SCSubgraphRef SubVWAP, SCSubgraphRef SubVWAPDev, int idx)
{
    float tp = (sc.BaseData[SC_HIGH][idx] + sc.BaseData[SC_LOW][idx] + sc.BaseData[SC_LAST][idx]) / 3.0f;
    float vol = sc.BaseData[SC_VOLUME][idx];
    int currDate = sc.BaseDateTimeIn[idx].GetDate();
    int prevDate = idx > 0 ? sc.BaseDateTimeIn[idx-1].GetDate() : 0;

    if (currDate != prevDate || idx == 0) {
        SubVWAP.Arrays[0][idx] = tp * vol;
        SubVWAP.Arrays[1][idx] = vol;
    } else {
        SubVWAP.Arrays[0][idx] = SubVWAP.Arrays[0][idx-1] + tp * vol;
        SubVWAP.Arrays[1][idx] = SubVWAP.Arrays[1][idx-1] + vol;
    }

    float cumVol = SubVWAP.Arrays[1][idx];
    SubVWAP[idx] = cumVol > 0 ? SubVWAP.Arrays[0][idx] / cumVol : sc.BaseData[SC_LAST][idx];

    float vwap = SubVWAP[idx];
    float close = sc.BaseData[SC_LAST][idx];
    float vwapDev = vwap > 0 ? ((close - vwap) / vwap) * 100.0f : 0.0f;
    SubVWAPDev[idx] = vwapDev;

    return vwap;
}
