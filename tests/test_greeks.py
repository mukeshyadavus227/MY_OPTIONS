"""Greeks tests: known values + finite-difference cross-checks.

The finite-difference checks are the strongest guarantee — every analytic Greek
is compared against a central-difference of the price (or of a lower-order
Greek) so a wrong formula or sign is caught regardless of textbook tables.
"""

import pytest

from myoptions import black_scholes as bs
from myoptions import greeks as g


BASE = dict(S=100.0, K=100.0, t=1.0, r=0.05, sigma=0.20, q=0.0)
ARGS = (100.0, 100.0, 1.0, 0.05, 0.20)  # S, K, t, r, sigma


def _price(S, K, t, r, sigma, kind):
    return bs.price(S, K, t, r, sigma, kind)


def test_known_first_order_call():
    assert g.delta(*ARGS, "call") == pytest.approx(0.636831, abs=1e-4)
    assert g.gamma(*ARGS) == pytest.approx(0.018762, abs=1e-5)
    assert g.vega(*ARGS) == pytest.approx(37.524035, abs=1e-3)
    assert g.theta(*ARGS, "call") == pytest.approx(-6.414028, abs=1e-3)
    assert g.rho(*ARGS, "call") == pytest.approx(53.232482, abs=1e-3)


def test_put_call_delta_relationship():
    # delta_call - delta_put = e^{-qt}; with q=0 that's 1.0
    dc = g.delta(*ARGS, "call")
    dp = g.delta(*ARGS, "put")
    assert dc - dp == pytest.approx(1.0, abs=1e-9)


def test_gamma_vega_identical_for_call_and_put():
    # both are kind-independent; just ensure positivity & finiteness
    assert g.gamma(*ARGS) > 0
    assert g.vega(*ARGS) > 0


def test_scaling_flags():
    assert g.vega(*ARGS, per_pct=True) == pytest.approx(g.vega(*ARGS) * 0.01)
    assert g.theta(*ARGS, "call", per_day=True) == pytest.approx(
        g.theta(*ARGS, "call") / 365.0
    )
    assert g.rho(*ARGS, "call", per_pct=True) == pytest.approx(g.rho(*ARGS, "call") * 0.01)


# --- Finite-difference cross-checks --------------------------------------

@pytest.mark.parametrize("kind", ["call", "put"])
def test_delta_fd(kind):
    S, K, t, r, sig = ARGS
    h = 1e-4
    fd = (_price(S + h, K, t, r, sig, kind) - _price(S - h, K, t, r, sig, kind)) / (2 * h)
    assert g.delta(*ARGS, kind) == pytest.approx(fd, abs=1e-5)


@pytest.mark.parametrize("kind", ["call", "put"])
def test_gamma_fd(kind):
    S, K, t, r, sig = ARGS
    h = 1e-2
    second = (
        _price(S + h, K, t, r, sig, kind)
        - 2 * _price(S, K, t, r, sig, kind)
        + _price(S - h, K, t, r, sig, kind)
    ) / (h * h)
    assert g.gamma(*ARGS) == pytest.approx(second, abs=1e-5)


@pytest.mark.parametrize("kind", ["call", "put"])
def test_vega_fd(kind):
    S, K, t, r, sig = ARGS
    h = 1e-5
    fd = (_price(S, K, t, r, sig + h, kind) - _price(S, K, t, r, sig - h, kind)) / (2 * h)
    assert g.vega(*ARGS) == pytest.approx(fd, abs=1e-3)


@pytest.mark.parametrize("kind", ["call", "put"])
def test_theta_fd(kind):
    # theta (calendar) = -dPrice/d(tau)
    S, K, t, r, sig = ARGS
    h = 1e-5
    dV_dtau = (_price(S, K, t + h, r, sig, kind) - _price(S, K, t - h, r, sig, kind)) / (2 * h)
    assert g.theta(*ARGS, kind) == pytest.approx(-dV_dtau, abs=1e-3)


@pytest.mark.parametrize("kind", ["call", "put"])
def test_rho_fd(kind):
    S, K, t, r, sig = ARGS
    h = 1e-6
    fd = (_price(S, K, t, r + h, sig, kind) - _price(S, K, t, r - h, sig, kind)) / (2 * h)
    assert g.rho(*ARGS, kind) == pytest.approx(fd, abs=1e-3)


def test_vanna_fd():
    # vanna = dDelta/dsigma
    S, K, t, r, sig = ARGS
    h = 1e-5
    fd = (g.delta(S, K, t, r, sig + h, "call") - g.delta(S, K, t, r, sig - h, "call")) / (2 * h)
    assert g.vanna(*ARGS) == pytest.approx(fd, abs=1e-3)


@pytest.mark.parametrize("kind", ["call", "put"])
def test_charm_fd(kind):
    # charm = dDelta/d(calendar) = -dDelta/d(tau)
    S, K, t, r, sig = ARGS
    h = 1e-5
    dDelta_dtau = (
        g.delta(S, K, t + h, r, sig, kind) - g.delta(S, K, t - h, r, sig, kind)
    ) / (2 * h)
    assert g.charm(*ARGS, kind) == pytest.approx(-dDelta_dtau, abs=1e-3)


def test_vomma_fd():
    # vomma = dVega/dsigma
    S, K, t, r, sig = ARGS
    h = 1e-5
    fd = (g.vega(S, K, t, r, sig + h) - g.vega(S, K, t, r, sig - h)) / (2 * h)
    assert g.vomma(*ARGS) == pytest.approx(fd, abs=1e-2)


def test_speed_fd():
    # speed = dGamma/dS
    S, K, t, r, sig = ARGS
    h = 1e-2
    fd = (g.gamma(S + h, K, t, r, sig) - g.gamma(S - h, K, t, r, sig)) / (2 * h)
    assert g.speed(*ARGS) == pytest.approx(fd, abs=1e-6)


def test_all_greeks_keys():
    res = g.all_greeks(*ARGS, "call")
    expected = {"price", "delta", "gamma", "vega", "theta", "rho",
                "vanna", "charm", "vomma", "speed"}
    assert set(res) == expected
    assert res["price"] == pytest.approx(10.450583, abs=1e-4)
