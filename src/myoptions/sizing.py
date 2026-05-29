"""Position sizing: Kelly criterion and fractional Kelly.

Pure standard library. These helpers return *fractions of capital* to allocate;
always clamp/scale to your own risk tolerance (full Kelly is notoriously
aggressive — most practitioners use a fraction such as 0.25-0.5).
"""

from __future__ import annotations

__all__ = ["kelly_binary", "kelly_continuous", "fractional_kelly"]


def kelly_binary(win_prob: float, win_loss_ratio: float) -> float:
    """Kelly fraction for a binary bet.

    Parameters
    ----------
    win_prob:
        Probability of a win, in [0, 1].
    win_loss_ratio:
        Payoff ratio ``b`` = (amount won per unit risked) / (amount lost). For
        an even-money bet ``b = 1``.

    Returns
    -------
    float
        Optimal fraction of capital. May be negative (no edge -> do not bet);
        callers typically ``max(0.0, ...)``.
    """
    if not 0.0 <= win_prob <= 1.0:
        raise ValueError("win_prob must be in [0, 1]")
    if win_loss_ratio <= 0:
        raise ValueError("win_loss_ratio must be positive")
    p, q, b = win_prob, 1.0 - win_prob, win_loss_ratio
    return (b * p - q) / b


def kelly_continuous(mean_return: float, variance: float) -> float:
    """Kelly fraction for continuously-distributed returns.

    ``f* = mean / variance`` (the Gaussian/Merton approximation). ``mean`` and
    ``variance`` should be expressed over the same period as the intended
    holding/rebalancing interval.
    """
    if variance <= 0:
        raise ValueError("variance must be positive")
    return mean_return / variance


def fractional_kelly(full_kelly: float, fraction: float = 0.5,
                     cap: float | None = 1.0) -> float:
    """Scale a full-Kelly fraction by ``fraction`` and clamp to ``[0, cap]``.

    ``cap=None`` disables the upper clamp (allows leverage > 1).
    """
    if fraction < 0:
        raise ValueError("fraction must be non-negative")
    f = max(0.0, full_kelly) * fraction
    if cap is not None:
        f = min(f, cap)
    return f
