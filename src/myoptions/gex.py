"""Gamma Exposure (GEX) and dealer-positioning analytics.

GEX estimates the aggregate gamma that options dealers must hedge. The common
convention (SqueezeMetrics / SpotGamma style) assumes dealers are *long* call
gamma and *short* put gamma, so:

    leg_gex = gamma * open_interest * multiplier * spot^2 * 0.01 * sign

where ``sign`` is +1 for calls and -1 for puts, and the ``spot^2 * 0.01`` term
expresses the dollar gamma per 1% move in the underlying.

A positive total GEX implies dealers buy dips / sell rips (vol-suppressing,
"positive gamma" regime); negative GEX implies the opposite (vol-amplifying).
The **gamma flip** is the spot level where total GEX crosses zero.

This module is pure standard library and works off any chain you can express as
a list of :class:`ChainRow`.
"""

from __future__ import annotations

from dataclasses import dataclass
from typing import Dict, List, Optional

from .greeks import gamma as bs_gamma

__all__ = ["ChainRow", "GexResult", "compute_gex", "gamma_flip"]


@dataclass
class ChainRow:
    strike: float
    kind: str  # "call" or "put"
    open_interest: float
    iv: float  # annualised implied vol for this contract
    t: float  # time to expiry in years


@dataclass
class GexResult:
    total: float
    by_strike: Dict[float, float]
    spot: float


def _sign(kind: str) -> int:
    k = kind.strip().lower()
    if k in ("c", "call"):
        return 1
    if k in ("p", "put"):
        return -1
    raise ValueError(f"kind must be call/put, got {kind!r}")


def compute_gex(
    chain: List[ChainRow],
    spot: float,
    r: float = 0.0,
    q: float = 0.0,
    multiplier: float = 100.0,
) -> GexResult:
    """Total and per-strike gamma exposure at ``spot`` (in $ per 1% move)."""
    by_strike: Dict[float, float] = {}
    total = 0.0
    for row in chain:
        if row.t <= 0 or row.iv <= 0:
            continue
        g = bs_gamma(spot, row.strike, row.t, r, row.iv, q)
        leg = g * row.open_interest * multiplier * spot * spot * 0.01 * _sign(row.kind)
        by_strike[row.strike] = by_strike.get(row.strike, 0.0) + leg
        total += leg
    return GexResult(total=total, by_strike=by_strike, spot=spot)


def gamma_flip(
    chain: List[ChainRow],
    spot_lo: float,
    spot_hi: float,
    r: float = 0.0,
    q: float = 0.0,
    multiplier: float = 100.0,
    steps: int = 200,
) -> Optional[float]:
    """Locate the gamma-flip spot (total GEX = 0) within ``[spot_lo, spot_hi]``.

    Returns the first zero crossing found scanning low->high, or ``None`` if
    total GEX keeps the same sign across the whole range.
    """
    if steps < 2 or spot_hi <= spot_lo:
        raise ValueError("require steps>=2 and spot_hi>spot_lo")
    prev_s = spot_lo
    prev_g = compute_gex(chain, prev_s, r, q, multiplier).total
    for i in range(1, steps):
        s = spot_lo + (spot_hi - spot_lo) * i / (steps - 1)
        g = compute_gex(chain, s, r, q, multiplier).total
        if prev_g == 0.0:
            return prev_s
        if prev_g * g < 0:
            # linear interpolation of the crossing
            return prev_s - prev_g * (s - prev_s) / (g - prev_g)
        prev_s, prev_g = s, g
    return None
