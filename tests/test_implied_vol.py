import pytest

from myoptions import black_scholes as bs
from myoptions import greeks as g
from myoptions.implied_vol import ImpliedVolError, implied_vol


@pytest.mark.parametrize("kind", ["call", "put"])
@pytest.mark.parametrize("true_sigma", [0.05, 0.12, 0.20, 0.45, 0.90])
@pytest.mark.parametrize("K", [80.0, 100.0, 125.0])
def test_round_trip_recovers_sigma(kind, true_sigma, K):
    S, t, r, q = 100.0, 0.5, 0.03, 0.0
    # Implied vol is only recoverable when the option has meaningful vega.
    # Deep ITM/OTM contracts at very low vol are essentially vega-free, so the
    # price is flat in sigma and the inverse problem is ill-posed.
    if g.vega(S, K, t, r, true_sigma, q) < 1e-4:
        pytest.skip("negligible vega: implied vol is ill-conditioned here")
    target = bs.price(S, K, t, r, true_sigma, kind, q)
    iv = implied_vol(target, S, K, t, r, kind, q)
    assert iv == pytest.approx(true_sigma, abs=1e-4)


def test_below_intrinsic_raises():
    # Deep ITM call: intrinsic ~ forward - K; ask for a price under it.
    S, K, t, r = 150.0, 100.0, 1.0, 0.05
    with pytest.raises(ImpliedVolError):
        implied_vol(1.0, S, K, t, r, "call")


def test_nonpositive_price_raises():
    with pytest.raises(ImpliedVolError):
        implied_vol(0.0, 100, 100, 1.0, 0.05, "call")


def test_zero_time_raises():
    with pytest.raises(ImpliedVolError):
        implied_vol(5.0, 100, 100, 0.0, 0.05, "call")


def test_unattainable_price_raises():
    # A call can never be worth more than the (discounted) spot; pick absurd.
    with pytest.raises(ImpliedVolError):
        implied_vol(99.0, 100, 100, 0.01, 0.0, "call", hi=10.0)
