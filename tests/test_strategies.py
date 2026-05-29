import pytest

from myoptions import strategies as st


def test_iron_condor_is_credit_with_capped_risk():
    # Short inner 95P/105C, long wings 90P/110C
    s = st.iron_condor(
        put_long_strike=90, put_long_premium=0.5,
        put_short_strike=95, put_short_premium=1.5,
        call_short_strike=105, call_short_premium=1.5,
        call_long_strike=110, call_long_premium=0.5,
    )
    # Net credit = (1.5 + 1.5) - (0.5 + 0.5) = 2.0 per share
    assert s.net_cash() == pytest.approx(2.0)
    res = s.analyze(spot_min=70, spot_max=130, steps=601)
    # Max profit = credit = 200; max loss = (wing width 5 - credit 2) * 100 = -300
    assert res.max_profit == pytest.approx(200.0, abs=1.0)
    assert res.max_loss == pytest.approx(-300.0, abs=1.0)


def test_long_straddle_two_breakevens():
    s = st.straddle(strike=100, call_premium=4.0, put_premium=4.0)
    res = s.analyze(spot_min=60, spot_max=140, steps=801)
    # Breakevens at 100 +/- 8 = 92 and 108
    bes = sorted(res.breakevens)
    assert len(bes) == 2
    assert bes[0] == pytest.approx(92.0, abs=0.2)
    assert bes[1] == pytest.approx(108.0, abs=0.2)


def test_long_call_butterfly_capped_profit():
    s = st.butterfly("call", 90, 11.0, 100, 4.5, 110, 1.0)
    # Net debit = 11 - 2*4.5 + 1 = 3.0 per share
    assert s.net_cash() == pytest.approx(-3.0)
    res = s.analyze(spot_min=70, spot_max=130, steps=601)
    # Peak at mid strike 100: width 10 - debit 3 = 7 => 700
    assert res.max_profit == pytest.approx(700.0, abs=2.0)
    assert res.max_loss == pytest.approx(-300.0, abs=1.0)


def test_cash_secured_put_matches_short_put():
    s = st.cash_secured_put(100, 3.0)
    assert s.pnl_at(100) == pytest.approx(300.0)
    assert s.pnl_at(80) == pytest.approx((80 - 100 + 3) * 100)


def test_collar_caps_both_sides():
    s = st.collar(100, put_strike=95, put_premium=2.0,
                  call_strike=105, call_premium=2.0)
    res = s.analyze(spot_min=70, spot_max=130, steps=601)
    # Symmetric 2.0/2.0 collar: floor near -5, ceiling near +5 per share
    assert res.max_loss == pytest.approx(-500.0, abs=5.0)
    assert res.max_profit == pytest.approx(500.0, abs=5.0)
