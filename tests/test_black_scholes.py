import math

import pytest

from myoptions import black_scholes as bs


# Canonical textbook case: S=K=100, t=1y, r=5%, sigma=20%, q=0
BASE = dict(S=100.0, K=100.0, t=1.0, r=0.05, sigma=0.20, q=0.0)


def test_atm_call_textbook_value():
    c = bs.price(kind="call", **BASE)
    assert c == pytest.approx(10.450583, abs=1e-4)


def test_atm_put_textbook_value():
    p = bs.price(kind="put", **BASE)
    assert p == pytest.approx(5.573526, abs=1e-4)


def test_put_call_parity():
    c = bs.price(kind="call", **BASE)
    p = bs.price(kind="put", **BASE)
    S, K, t, r, q = BASE["S"], BASE["K"], BASE["t"], BASE["r"], BASE["q"]
    lhs = c - p
    rhs = S * math.exp(-q * t) - K * math.exp(-r * t)
    assert lhs == pytest.approx(rhs, abs=1e-9)


def test_dividend_yield_lowers_call_raises_put():
    c0 = bs.price(kind="call", **BASE)
    p0 = bs.price(kind="put", **BASE)
    div = {**BASE, "q": 0.03}
    assert bs.price(kind="call", **div) < c0
    assert bs.price(kind="put", **div) > p0


def test_expiry_returns_intrinsic():
    assert bs.price(110, 100, 0.0, 0.05, 0.2, "call") == pytest.approx(10.0)
    assert bs.price(90, 100, 0.0, 0.05, 0.2, "call") == pytest.approx(0.0)
    assert bs.price(90, 100, 0.0, 0.05, 0.2, "put") == pytest.approx(10.0)


def test_zero_vol_returns_discounted_intrinsic():
    # With sigma=0 the forward is deterministic.
    fwd = 100 * math.exp(0.05 * 1.0)
    expected = math.exp(-0.05) * max(fwd - 100, 0.0)
    assert bs.price(100, 100, 1.0, 0.05, 0.0, "call") == pytest.approx(expected)


def test_invalid_inputs():
    with pytest.raises(ValueError):
        bs.price(-1, 100, 1, 0.05, 0.2, "call")
    with pytest.raises(ValueError):
        bs.price(100, 100, 1, 0.05, 0.2, "banana")


def test_monotonic_in_vol():
    prev = -1.0
    for sig in (0.05, 0.1, 0.2, 0.4, 0.8):
        c = bs.price(100, 100, 1.0, 0.05, sig, "call")
        assert c > prev
        prev = c
