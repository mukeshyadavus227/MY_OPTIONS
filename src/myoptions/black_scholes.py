"""Black-Scholes-Merton option pricing.

Pure standard-library implementation (``math`` + ``statistics.NormalDist``) so
the module can be imported anywhere with zero third-party dependencies.

All functions use continuously-compounded rates and a continuous dividend
yield ``q``. Set ``q=0`` for non-dividend-paying underlyings, or ``q=r`` to
recover the Black-76 future/forward pricing convention.

Conventions
-----------
* ``S``     spot price of the underlying
* ``K``     strike price
* ``t``     time to expiry in years (e.g. 30/365 for 30 calendar days)
* ``r``     risk-free rate (annualised, continuous), e.g. 0.05 for 5%
* ``sigma`` annualised volatility, e.g. 0.20 for 20%
* ``q``     continuous dividend yield (annualised), default 0.0
* ``kind``  ``"call"`` or ``"put"``
"""

from __future__ import annotations

import math
from statistics import NormalDist

__all__ = ["d1", "d2", "price", "forward_price", "OptionType"]

_N = NormalDist()  # standard normal


def _cdf(x: float) -> float:
    return _N.cdf(x)


def _pdf(x: float) -> float:
    return _N.pdf(x)


def _normalise_kind(kind: str) -> str:
    k = kind.strip().lower()
    if k in ("c", "call"):
        return "call"
    if k in ("p", "put"):
        return "put"
    raise ValueError(f"kind must be 'call' or 'put', got {kind!r}")


# Backwards/ergonomic alias used by some callers.
class OptionType:
    CALL = "call"
    PUT = "put"


def _validate(S: float, K: float, t: float, sigma: float) -> None:
    if S <= 0:
        raise ValueError("S (spot) must be positive")
    if K <= 0:
        raise ValueError("K (strike) must be positive")
    if t < 0:
        raise ValueError("t (time to expiry) must be non-negative")
    if sigma < 0:
        raise ValueError("sigma (volatility) must be non-negative")


def d1(S: float, K: float, t: float, r: float, sigma: float, q: float = 0.0) -> float:
    """First Black-Scholes auxiliary term."""
    _validate(S, K, t, sigma)
    if t == 0 or sigma == 0:
        # Degenerate: push d1 to +/- inf depending on moneyness so that
        # downstream N(d1) collapses to the intrinsic-value indicator.
        fwd = S * math.exp((r - q) * t)
        return math.inf if fwd > K else (-math.inf if fwd < K else 0.0)
    return (math.log(S / K) + (r - q + 0.5 * sigma * sigma) * t) / (sigma * math.sqrt(t))


def d2(S: float, K: float, t: float, r: float, sigma: float, q: float = 0.0) -> float:
    """Second Black-Scholes auxiliary term."""
    if t == 0 or sigma == 0:
        return d1(S, K, t, r, sigma, q)
    return d1(S, K, t, r, sigma, q) - sigma * math.sqrt(t)


def forward_price(S: float, t: float, r: float, q: float = 0.0) -> float:
    """Forward price of the underlying at expiry."""
    return S * math.exp((r - q) * t)


def price(
    S: float,
    K: float,
    t: float,
    r: float,
    sigma: float,
    kind: str = "call",
    q: float = 0.0,
) -> float:
    """Black-Scholes-Merton fair value of a European option.

    Handles the expiry/zero-vol limit by returning discounted intrinsic value.
    """
    kind = _normalise_kind(kind)
    _validate(S, K, t, sigma)

    if t == 0 or sigma == 0:
        fwd = forward_price(S, t, r, q)
        disc = math.exp(-r * t)
        if kind == "call":
            return disc * max(fwd - K, 0.0)
        return disc * max(K - fwd, 0.0)

    _d1 = d1(S, K, t, r, sigma, q)
    _d2 = _d1 - sigma * math.sqrt(t)
    disc_q = math.exp(-q * t)
    disc_r = math.exp(-r * t)
    if kind == "call":
        return S * disc_q * _cdf(_d1) - K * disc_r * _cdf(_d2)
    return K * disc_r * _cdf(-_d2) - S * disc_q * _cdf(-_d1)
