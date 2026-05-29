"""Pre-built option strategy constructors.

Each helper returns a :class:`~myoptions.payoff.Strategy` so the caller can run
``.analyze()`` for payoff curves, break-evens, and max profit/loss.

Premiums are per-share positive numbers; the constructors apply the correct
long/short signs. ``multiplier`` defaults to 100 (US equity options).
"""

from __future__ import annotations

from .payoff import Leg, Strategy

__all__ = [
    "long_call",
    "long_put",
    "covered_call",
    "cash_secured_put",
    "protective_put",
    "collar",
    "vertical_spread",
    "straddle",
    "strangle",
    "iron_condor",
    "butterfly",
]


def _strategy(legs, multiplier):
    return Strategy(legs=legs, contract_multiplier=multiplier)


def long_call(strike, premium, qty=1, multiplier=100):
    return _strategy([Leg("call", strike, qty, premium)], multiplier)


def long_put(strike, premium, qty=1, multiplier=100):
    return _strategy([Leg("put", strike, qty, premium)], multiplier)


def covered_call(stock_price, call_strike, call_premium, qty=1, multiplier=100):
    """Long 100*qty shares + short ``qty`` calls."""
    return _strategy(
        [
            Leg("stock", None, qty, stock_price),
            Leg("call", call_strike, -qty, call_premium),
        ],
        multiplier,
    )


def cash_secured_put(put_strike, put_premium, qty=1, multiplier=100):
    """Short ``qty`` puts (cash-secured). The 'wheel' entry leg."""
    return _strategy([Leg("put", put_strike, -qty, put_premium)], multiplier)


def protective_put(stock_price, put_strike, put_premium, qty=1, multiplier=100):
    return _strategy(
        [
            Leg("stock", None, qty, stock_price),
            Leg("put", put_strike, qty, put_premium),
        ],
        multiplier,
    )


def collar(stock_price, put_strike, put_premium, call_strike, call_premium,
           qty=1, multiplier=100):
    """Long stock + long protective put + short covered call."""
    return _strategy(
        [
            Leg("stock", None, qty, stock_price),
            Leg("put", put_strike, qty, put_premium),
            Leg("call", call_strike, -qty, call_premium),
        ],
        multiplier,
    )


def vertical_spread(kind, long_strike, long_premium, short_strike, short_premium,
                    qty=1, multiplier=100):
    """Generic two-leg vertical (bull/bear call or put) spread.

    Long the ``long_strike`` leg, short the ``short_strike`` leg of the same
    ``kind`` ('call' or 'put').
    """
    return _strategy(
        [
            Leg(kind, long_strike, qty, long_premium),
            Leg(kind, short_strike, -qty, short_premium),
        ],
        multiplier,
    )


def straddle(strike, call_premium, put_premium, qty=1, multiplier=100):
    """Long straddle (long call + long put at the same strike)."""
    return _strategy(
        [
            Leg("call", strike, qty, call_premium),
            Leg("put", strike, qty, put_premium),
        ],
        multiplier,
    )


def strangle(call_strike, call_premium, put_strike, put_premium, qty=1, multiplier=100):
    """Long strangle (long OTM call + long OTM put)."""
    return _strategy(
        [
            Leg("call", call_strike, qty, call_premium),
            Leg("put", put_strike, qty, put_premium),
        ],
        multiplier,
    )


def iron_condor(
    put_long_strike, put_long_premium,
    put_short_strike, put_short_premium,
    call_short_strike, call_short_premium,
    call_long_strike, call_long_premium,
    qty=1, multiplier=100,
):
    """Short iron condor: short inner put+call, long outer wings. Net credit."""
    return _strategy(
        [
            Leg("put", put_long_strike, qty, put_long_premium),
            Leg("put", put_short_strike, -qty, put_short_premium),
            Leg("call", call_short_strike, -qty, call_short_premium),
            Leg("call", call_long_strike, qty, call_long_premium),
        ],
        multiplier,
    )


def butterfly(kind, low_strike, low_premium, mid_strike, mid_premium,
              high_strike, high_premium, qty=1, multiplier=100):
    """Long butterfly: long 1 low, short 2 mid, long 1 high (same ``kind``)."""
    return _strategy(
        [
            Leg(kind, low_strike, qty, low_premium),
            Leg(kind, mid_strike, -2 * qty, mid_premium),
            Leg(kind, high_strike, qty, high_premium),
        ],
        multiplier,
    )
