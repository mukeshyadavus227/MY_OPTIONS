#pragma once
// ============================================================================
// edge_indicators.h -- Technical Indicator Calculations
// EdgeComposite V2.5 | MNQ Intraday Trading System
// ============================================================================
// Provides: CalcATR_EMA, CalcRSI, CalcRSquared
// All functions are static and depend only on SCStudyInterfaceRef.
// ============================================================================
#include "sierrachart.h"

// EMA-smoothed Average True Range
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

// Wilder-smoothed Relative Strength Index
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

// Linear Regression R-Squared (trend strength, 0.0-1.0)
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
