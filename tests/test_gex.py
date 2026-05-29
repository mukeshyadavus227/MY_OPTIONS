import pytest

from myoptions.gex import ChainRow, compute_gex, gamma_flip


def _symmetric_chain(oi_call=1000, oi_put=1000):
    return [
        ChainRow(strike=100, kind="call", open_interest=oi_call, iv=0.2, t=0.1),
        ChainRow(strike=100, kind="put", open_interest=oi_put, iv=0.2, t=0.1),
    ]


def test_calls_add_puts_subtract():
    spot = 100.0
    calls_only = compute_gex([ChainRow(100, "call", 1000, 0.2, 0.1)], spot)
    puts_only = compute_gex([ChainRow(100, "put", 1000, 0.2, 0.1)], spot)
    assert calls_only.total > 0
    assert puts_only.total < 0
    # equal OI => cancel
    assert puts_only.total == pytest.approx(-calls_only.total, rel=1e-9)


def test_net_positive_when_more_call_oi():
    res = compute_gex(_symmetric_chain(oi_call=2000, oi_put=1000), 100.0)
    assert res.total > 0


def test_by_strike_aggregation():
    chain = [
        ChainRow(100, "call", 1000, 0.2, 0.1),
        ChainRow(100, "put", 500, 0.2, 0.1),
        ChainRow(110, "call", 800, 0.2, 0.1),
    ]
    res = compute_gex(chain, 100.0)
    assert set(res.by_strike) == {100.0, 110.0}
    assert res.total == pytest.approx(sum(res.by_strike.values()), rel=1e-12)


def test_skips_expired_or_zero_iv():
    chain = [
        ChainRow(100, "call", 1000, 0.0, 0.1),  # zero iv -> skip
        ChainRow(100, "call", 1000, 0.2, 0.0),  # expired -> skip
    ]
    assert compute_gex(chain, 100.0).total == 0.0


def test_gamma_flip_found_between_call_and_put_walls():
    # Put gamma concentrated low, call gamma high -> flip in between.
    chain = [
        ChainRow(strike=90, kind="put", open_interest=5000, iv=0.25, t=0.05),
        ChainRow(strike=110, kind="call", open_interest=5000, iv=0.25, t=0.05),
    ]
    flip = gamma_flip(chain, spot_lo=80, spot_hi=120, steps=400)
    assert flip is not None
    assert 90 < flip < 110


def test_gamma_flip_none_when_no_crossing():
    chain = [ChainRow(100, "call", 1000, 0.2, 0.1)]  # always positive
    assert gamma_flip(chain, 80, 120, steps=100) is None
