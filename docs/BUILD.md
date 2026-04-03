# Build Guide

## Prerequisites

- Sierra Chart (version 2500+ recommended)
- Windows (Sierra Chart is Windows-native; can run via Wine on Linux/Mac)

## Method 1: Sierra Chart Remote Build (Recommended)

1. Copy the entire contents of `src/` into Sierra Chart's `ACS_Source/` directory:
   ```
   ACS_Source/
     EdgeComposite_V2.5.cpp
     include/
       edge_common.h
       edge_indicators.h
       edge_vwap.h
       edge_time.h
       edge_risk.h
     strategies/
       edge_a_opening_fade.h
       edge_b_vwap_rsi.h
   ```
2. In Sierra Chart: **Analysis > Build Custom Studies DLL**
3. The remote compiler builds and downloads the resulting DLL automatically
4. Apply the study to your chart: **Analysis > Studies > Add > Edge Composite V2.5**

## Method 2: Local MSVC Build

1. Install Visual Studio (Community edition is sufficient) with C++ workload
2. Create a DLL project targeting x64
3. Add Sierra Chart's `ACS_Source/` to your include path (for `sierrachart.h`)
4. Add `src/EdgeComposite_V2.5.cpp` as source
5. Build as Release x64 DLL
6. Copy the output `.dll` to Sierra Chart's `Data/` directory

## Deployment

After building, restart Sierra Chart or use **Analysis > Reload Custom Studies DLL** to load the updated study.

## Verify

1. Apply "Edge Composite V2.5" to an MNQ 5-minute chart
2. Check the Sierra Chart message log for any errors
3. You should see VWAP overlay (orange line) and OR lines (blue dashes)
4. In simulation mode, verify diagnostic messages appear at 60 minutes from open

## Troubleshooting

- **"Cannot find sierrachart.h"**: Ensure the `include/` and `strategies/` subdirectories are inside `ACS_Source/`, at the same level as `EdgeComposite_V2.5.cpp`
- **Linker errors**: All helper functions are `static` to avoid duplicate symbol issues. If you add new `.cpp` files, ensure they don't conflict with `SCDLLName()`
- **No signals appearing**: Check that the study is applied to a chart with CME session template and sufficient historical data (at least `InWarmup` bars)
