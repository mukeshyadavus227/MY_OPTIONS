"""Multi-leg option strategy payoff and risk metrics.

Models a strategy as a list of :class:`Leg` objects (options and/or stock) and
computes expiration payoff/P&L curves, break-evens, and max profit/loss.

Pure standard library. ``contract_multiplier`` defaults to 100 (US equity
options); set to 1 to reason in per-share terms.
"""

from __future__ import annotations

from dataclasses import dataclass, field
from typing import List, Optional

from .black_scholes import _normalise_kind

__all__ = ["Leg", "Strategy", "PayoffResult"]


@dataclass
class Leg:
    """A single position leg.

    Parameters
    ----------
    kind:
        ``"call"``, ``"put"`` or ``"stock"``.
    strike:
        Strike price for options; ignored for stock (use ``None``).
    quantity:
        Signed contracts (options) or shares-in-multiples (stock). Positive is
        long, negative is short.
    premium:
        Per-share premium paid (long) or received (short) for options, or the
        per-share entry price for stock. Always entered as a positive number;
        the sign of ``quantity`` determines cash direction.
    """

    kind: str
    strike: Optional[float]
    quantity: float
    premium: float

    def __post_init__(self):
        k = self.kind.strip().lower()
        if k == "stock":
            self.kind = "stock"
            self.strike = None
        else:
            self.kind = _normalise_kind(k)
            if self.strike is None or self.strike <= 0:
                raise ValueError("option legs require a positive strike")
        if self.premium < 0:
            raise ValueError("premium must be entered as a positive number")

    def intrinsic(self, spot: float) -> float:
        """Per-share value of the leg at ``spot`` on expiry (excl. premium)."""
        if self.kind == "stock":
            return spot
        if self.kind == "call":
            return max(spot - self.strike, 0.0)
        return max(self.strike - spot, 0.0)

    def entry_cash(self) -> float:
        """Signed per-share cash at entry (negative = debit paid)."""
        return -self.quantity * self.premium

    def payoff_at(self, spot: float) -> float:
        """Signed per-share P&L of this leg at expiry for the given spot."""
        return self.quantity * self.intrinsic(spot) + self.entry_cash()


@dataclass
class PayoffResult:
    spots: List[float]
    pnl: List[float]
    breakevens: List[float]
    max_profit: float
    max_loss: float
    net_debit: float  # positive = net debit paid, negative = net credit


@dataclass
class Strategy:
    legs: List[Leg] = field(default_factory=list)
    contract_multiplier: float = 100.0

    def add(self, leg: Leg) -> "Strategy":
        self.legs.append(leg)
        return self

    def net_cash(self) -> float:
        """Net entry cash per multiplier unit (negative = debit)."""
        return sum(leg.entry_cash() for leg in self.legs)

    def pnl_at(self, spot: float) -> float:
        """Total P&L (in account currency) at expiry for ``spot``."""
        per_share = sum(leg.payoff_at(spot) for leg in self.legs)
        return per_share * self.contract_multiplier

    def _strikes(self) -> List[float]:
        return sorted({leg.strike for leg in self.legs if leg.strike is not None})

    def analyze(
        self,
        spot_min: Optional[float] = None,
        spot_max: Optional[float] = None,
        steps: int = 400,
    ) -> PayoffResult:
        """Compute the payoff curve and risk metrics over a spot range."""
        strikes = self._strikes()
        if spot_min is None or spot_max is None:
            if strikes:
                lo, hi = strikes[0], strikes[-1]
                pad = max(hi * 0.5, (hi - lo))
                spot_min = 0.0 if spot_min is None else spot_min
                spot_max = hi + pad if spot_max is None else spot_max
            else:  # stock-only
                spot_min = 0.0 if spot_min is None else spot_min
                spot_max = 200.0 if spot_max is None else spot_max
        if steps < 2:
            raise ValueError("steps must be >= 2")

        # Sample on a uniform grid plus the exact strikes (kinks live there).
        grid = [spot_min + (spot_max - spot_min) * i / (steps - 1) for i in range(steps)]
        for k in strikes:
            if spot_min <= k <= spot_max:
                grid.append(k)
        grid = sorted(set(grid))

        pnl = [self.pnl_at(s) for s in grid]
        max_profit = max(pnl)
        max_loss = min(pnl)

        # Break-evens via linear interpolation across sign changes.
        breakevens: List[float] = []
        for i in range(1, len(grid)):
            y0, y1 = pnl[i - 1], pnl[i]
            if y0 == 0.0:
                breakevens.append(grid[i - 1])
            elif y0 * y1 < 0:
                x0, x1 = grid[i - 1], grid[i]
                breakevens.append(x0 - y0 * (x1 - x0) / (y1 - y0))
        if pnl[-1] == 0.0:
            breakevens.append(grid[-1])
        breakevens = sorted({round(b, 6) for b in breakevens})

        return PayoffResult(
            spots=grid,
            pnl=pnl,
            breakevens=breakevens,
            max_profit=max_profit,
            max_loss=max_loss,
            net_debit=-self.net_cash() * self.contract_multiplier,
        )
