"""Option Greeks: first-order and higher-order sensitivities.

Pure standard-library (``math`` + ``statistics.NormalDist``). Conventions match
:mod:`myoptions.black_scholes` (continuous rate ``r`` and dividend yield ``q``,
time ``t`` in years, ``sigma`` annualised).

Scaling
-------
The functions return *raw* partial derivatives by default:

* ``vega``  is per **1.00** change in volatility (i.e. per 100 vol points).
* ``theta`` is per **1 year** of calendar time.
* ``rho``   is per **1.00** change in rate.

For trader-friendly units use the ``per_pct`` / ``per_day`` flags or the
:func:`all_greeks` convenience wrapper, which exposes the common conventions
(vega per 1 vol-point, theta per calendar day, rho per 1 rate-point).
"""

from __future__ import annotations

import math
from statistics import NormalDist

from .black_scholes import _normalise_kind, _validate, d1 as _d1f, price as _bs_price

__all__ = [
    "delta",
    "gamma",
    "vega",
    "theta",
    "rho",
    "vanna",
    "charm",
    "vomma",
    "speed",
    "all_greeks",
]

_N = NormalDist()
_cdf = _N.cdf
_pdf = _N.pdf


def _terms(S, K, t, r, sigma, q):
    """Return (_d1, _d2, sqrt_t) with degenerate guards handled by caller."""
    sqrt_t = math.sqrt(t)
    _d1 = _d1f(S, K, t, r, sigma, q)
    _d2 = _d1 - sigma * sqrt_t
    return _d1, _d2, sqrt_t


def delta(S, K, t, r, sigma, kind="call", q=0.0):
    """∂Price/∂S."""
    kind = _normalise_kind(kind)
    _validate(S, K, t, sigma)
    if t == 0 or sigma == 0:
        fwd = S * math.exp((r - q) * t)
        itm = fwd > K
        if kind == "call":
            return math.exp(-q * t) if itm else 0.0
        return -math.exp(-q * t) if not itm else 0.0
    _d1, _, _ = _terms(S, K, t, r, sigma, q)
    disc_q = math.exp(-q * t)
    if kind == "call":
        return disc_q * _cdf(_d1)
    return disc_q * (_cdf(_d1) - 1.0)


def gamma(S, K, t, r, sigma, q=0.0):
    """∂²Price/∂S² (identical for calls and puts)."""
    _validate(S, K, t, sigma)
    if t == 0 or sigma == 0:
        return 0.0
    _d1, _, sqrt_t = _terms(S, K, t, r, sigma, q)
    return math.exp(-q * t) * _pdf(_d1) / (S * sigma * sqrt_t)


def vega(S, K, t, r, sigma, q=0.0, per_pct=False):
    """∂Price/∂sigma. Same for calls and puts.

    ``per_pct=True`` scales to a 1 vol-point (0.01) move.
    """
    _validate(S, K, t, sigma)
    if t == 0 or sigma == 0:
        return 0.0
    _d1, _, sqrt_t = _terms(S, K, t, r, sigma, q)
    v = S * math.exp(-q * t) * _pdf(_d1) * sqrt_t
    return v * 0.01 if per_pct else v


def theta(S, K, t, r, sigma, kind="call", q=0.0, per_day=False):
    """∂Price/∂t expressed as time *decay* (negative for long options).

    ``per_day=True`` divides by 365 to give calendar-day decay.
    """
    kind = _normalise_kind(kind)
    _validate(S, K, t, sigma)
    if t == 0 or sigma == 0:
        return 0.0
    _d1, _d2, sqrt_t = _terms(S, K, t, r, sigma, q)
    disc_q = math.exp(-q * t)
    disc_r = math.exp(-r * t)
    term1 = -disc_q * S * _pdf(_d1) * sigma / (2.0 * sqrt_t)
    if kind == "call":
        th = term1 - r * K * disc_r * _cdf(_d2) + q * S * disc_q * _cdf(_d1)
    else:
        th = term1 + r * K * disc_r * _cdf(-_d2) - q * S * disc_q * _cdf(-_d1)
    return th / 365.0 if per_day else th


def rho(S, K, t, r, sigma, kind="call", q=0.0, per_pct=False):
    """∂Price/∂r. ``per_pct=True`` scales to a 1 rate-point (0.01) move."""
    kind = _normalise_kind(kind)
    _validate(S, K, t, sigma)
    if t == 0 or sigma == 0:
        return 0.0
    _, _d2, _ = _terms(S, K, t, r, sigma, q)
    disc_r = math.exp(-r * t)
    if kind == "call":
        rh = K * t * disc_r * _cdf(_d2)
    else:
        rh = -K * t * disc_r * _cdf(-_d2)
    return rh * 0.01 if per_pct else rh


# --- Higher-order Greeks -------------------------------------------------

def vanna(S, K, t, r, sigma, q=0.0):
    """∂Delta/∂sigma = ∂Vega/∂S (same for calls and puts)."""
    _validate(S, K, t, sigma)
    if t == 0 or sigma == 0:
        return 0.0
    _d1, _d2, sqrt_t = _terms(S, K, t, r, sigma, q)
    return -math.exp(-q * t) * _pdf(_d1) * _d2 / sigma


def charm(S, K, t, r, sigma, kind="call", q=0.0):
    """∂Delta/∂t (delta decay / "delta bleed")."""
    kind = _normalise_kind(kind)
    _validate(S, K, t, sigma)
    if t == 0 or sigma == 0:
        return 0.0
    _d1, _d2, sqrt_t = _terms(S, K, t, r, sigma, q)
    disc_q = math.exp(-q * t)
    common = disc_q * _pdf(_d1) * (2.0 * (r - q) * t - _d2 * sigma * sqrt_t) / (
        2.0 * t * sigma * sqrt_t
    )
    if kind == "call":
        return q * disc_q * _cdf(_d1) - common
    return -q * disc_q * _cdf(-_d1) - common


def vomma(S, K, t, r, sigma, q=0.0):
    """∂Vega/∂sigma (a.k.a. volga; same for calls and puts)."""
    _validate(S, K, t, sigma)
    if t == 0 or sigma == 0:
        return 0.0
    _d1, _d2, sqrt_t = _terms(S, K, t, r, sigma, q)
    v = S * math.exp(-q * t) * _pdf(_d1) * sqrt_t
    return v * _d1 * _d2 / sigma


def speed(S, K, t, r, sigma, q=0.0):
    """∂Gamma/∂S (third derivative of price w.r.t. spot)."""
    _validate(S, K, t, sigma)
    if t == 0 or sigma == 0:
        return 0.0
    _d1, _, sqrt_t = _terms(S, K, t, r, sigma, q)
    g = math.exp(-q * t) * _pdf(_d1) / (S * sigma * sqrt_t)
    return -g / S * (_d1 / (sigma * sqrt_t) + 1.0)


def all_greeks(S, K, t, r, sigma, kind="call", q=0.0):
    """Return a dict of trader-friendly Greeks.

    ``vega`` per 1 vol-point, ``theta`` per calendar day, ``rho`` per
    1 rate-point. Higher-order Greeks are returned raw.
    """
    kind = _normalise_kind(kind)
    return {
        "price": _bs_price(S, K, t, r, sigma, kind, q),
        "delta": delta(S, K, t, r, sigma, kind, q),
        "gamma": gamma(S, K, t, r, sigma, q),
        "vega": vega(S, K, t, r, sigma, q, per_pct=True),
        "theta": theta(S, K, t, r, sigma, kind, q, per_day=True),
        "rho": rho(S, K, t, r, sigma, kind, q, per_pct=True),
        "vanna": vanna(S, K, t, r, sigma, q),
        "charm": charm(S, K, t, r, sigma, kind, q),
        "vomma": vomma(S, K, t, r, sigma, q),
        "speed": speed(S, K, t, r, sigma, q),
    }
