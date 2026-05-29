"""Implied volatility solver.

Inverts the Black-Scholes-Merton price for ``sigma`` using Newton-Raphson with
a robust bisection fallback. Pure standard library.
"""

from __future__ import annotations

import math

from .black_scholes import _normalise_kind, _validate, forward_price, price
from .greeks import vega

__all__ = ["implied_vol", "ImpliedVolError"]


class ImpliedVolError(ValueError):
    """Raised when an implied volatility cannot be recovered."""


def _intrinsic(S, K, t, r, q, kind):
    fwd = forward_price(S, t, r, q)
    disc = math.exp(-r * t)
    if kind == "call":
        return disc * max(fwd - K, 0.0)
    return disc * max(K - fwd, 0.0)


def implied_vol(
    target_price: float,
    S: float,
    K: float,
    t: float,
    r: float,
    kind: str = "call",
    q: float = 0.0,
    tol: float = 1e-8,
    max_iter: int = 100,
    lo: float = 1e-6,
    hi: float = 10.0,
):
    """Return the Black-Scholes implied volatility for ``target_price``.

    Parameters
    ----------
    target_price:
        Observed option premium to match.
    lo, hi:
        Volatility search bracket (defaults 0.0001% .. 1000%).

    Raises
    ------
    ImpliedVolError
        If the price is below intrinsic value, non-positive, or no volatility
        in ``[lo, hi]`` reproduces it (e.g. price above the no-arbitrage bound).
    """
    kind = _normalise_kind(kind)
    _validate(S, K, t, 0.0)
    if target_price <= 0:
        raise ImpliedVolError("target_price must be positive")
    if t == 0:
        raise ImpliedVolError("cannot imply volatility at zero time to expiry")

    intrinsic = _intrinsic(S, K, t, r, q, kind)
    if target_price < intrinsic - tol:
        raise ImpliedVolError(
            f"target_price {target_price:.6f} is below intrinsic value {intrinsic:.6f}"
        )

    def f(sig):
        return price(S, K, t, r, sig, kind, q) - target_price

    f_lo, f_hi = f(lo), f(hi)
    if f_lo * f_hi > 0:
        # No sign change in the bracket -> price not attainable.
        raise ImpliedVolError(
            "target_price outside attainable range for sigma in "
            f"[{lo}, {hi}] (f_lo={f_lo:.4g}, f_hi={f_hi:.4g})"
        )

    # Newton-Raphson seeded with a Brenner-Subrahmanyam style guess, kept
    # inside the bracket; fall back to bisection whenever a step misbehaves.
    sigma = max(lo, min(hi, math.sqrt(2.0 * math.pi / t) * target_price / S))
    for _ in range(max_iter):
        diff = f(sigma)
        if abs(diff) < tol:
            return sigma
        v = vega(S, K, t, r, sigma, q)
        if v < 1e-12:
            break  # flat region -> hand off to bisection
        step = diff / v
        nxt = sigma - step
        if not (lo < nxt < hi):
            break
        sigma = nxt
        # Maintain the bracket as we go.
        if f(sigma) > 0:
            hi = sigma
        else:
            lo = sigma

    # Bisection fallback (guaranteed convergence given the sign change).
    for _ in range(max_iter):
        mid = 0.5 * (lo + hi)
        fm = f(mid)
        if abs(fm) < tol or (hi - lo) < tol:
            return mid
        if f_lo * fm < 0:
            hi = mid
        else:
            lo, f_lo = mid, fm
    return 0.5 * (lo + hi)
