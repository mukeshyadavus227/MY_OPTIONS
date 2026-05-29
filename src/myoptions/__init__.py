"""myoptions — a zero-dependency options analytics toolkit.

A small, well-tested, pure-standard-library core for options math:

* :mod:`myoptions.black_scholes` — Black-Scholes-Merton pricing
* :mod:`myoptions.greeks` — first- and higher-order Greeks
* :mod:`myoptions.implied_vol` — implied volatility solver
* :mod:`myoptions.payoff` — multi-leg payoff/P&L engine
* :mod:`myoptions.strategies` — pre-built strategy constructors
* :mod:`myoptions.gex` — gamma exposure / dealer positioning
* :mod:`myoptions.sizing` — Kelly criterion position sizing

It has no third-party runtime dependencies, so it can be vendored or imported
by any project in the stack (data pipelines, backtesters, execution engines)
without pulling in numpy/scipy/pandas.
"""

from __future__ import annotations

from . import black_scholes, greeks, gex, implied_vol, payoff, sizing, strategies
from .black_scholes import price
from .greeks import all_greeks
from .implied_vol import ImpliedVolError, implied_vol
from .payoff import Leg, Strategy
from .sizing import fractional_kelly, kelly_binary, kelly_continuous

__version__ = "0.1.0"

__all__ = [
    "__version__",
    "black_scholes",
    "greeks",
    "gex",
    "implied_vol",
    "payoff",
    "sizing",
    "strategies",
    "price",
    "all_greeks",
    "implied_vol",
    "ImpliedVolError",
    "Leg",
    "Strategy",
    "kelly_binary",
    "kelly_continuous",
    "fractional_kelly",
]
