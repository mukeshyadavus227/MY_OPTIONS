import pytest

from myoptions.payoff import Leg, Strategy


def test_long_call_payoff_and_breakeven():
    s = Strategy([Leg("call", 100, 1, 5.0)], contract_multiplier=100)
    res = s.analyze(spot_min=50, spot_max=150, steps=201)
    # Below strike: lose the premium * 100
    assert s.pnl_at(90) == pytest.approx(-500.0)
    # At 110: intrinsic 10, minus 5 premium = +5/share => +500
    assert s.pnl_at(110) == pytest.approx(500.0)
    # Breakeven at strike + premium = 105
    assert any(abs(b - 105.0) < 1e-6 for b in res.breakevens)
    assert res.max_loss == pytest.approx(-500.0)


def test_short_put_credit():
    # Cash-secured put: short 1 put @100 for 3.0 credit
    s = Strategy([Leg("put", 100, -1, 3.0)], contract_multiplier=100)
    assert s.net_cash() == pytest.approx(3.0)  # credit per share
    res = s.analyze(spot_min=0, spot_max=200, steps=201)
    assert res.net_debit == pytest.approx(-300.0)  # negative debit == credit
    # Max profit is the credit kept if expires OTM
    assert res.max_profit == pytest.approx(300.0)
    # Breakeven at 100 - 3 = 97
    assert any(abs(b - 97.0) < 1e-6 for b in res.breakevens)


def test_bull_call_spread_capped():
    # Long 100 call @6, short 110 call @2 => net debit 4
    s = Strategy(
        [Leg("call", 100, 1, 6.0), Leg("call", 110, -1, 2.0)],
        contract_multiplier=100,
    )
    res = s.analyze(spot_min=80, spot_max=130, steps=251)
    # Max loss = net debit = 4 * 100 = 400
    assert res.max_loss == pytest.approx(-400.0, abs=1e-6)
    # Max profit = (110-100 - 4) * 100 = 600
    assert res.max_profit == pytest.approx(600.0, abs=1e-6)


def test_covered_call_pnl():
    # Long stock @100, short 105 call @3
    s = Strategy(
        [Leg("stock", None, 1, 100.0), Leg("call", 105, -1, 3.0)],
        contract_multiplier=100,
    )
    # At 105: stock +5, short call 0 intrinsic, +3 premium => +8/share
    assert s.pnl_at(105) == pytest.approx(800.0)
    # At 120 (capped): stock +20, call -15 intrinsic, +3 => +8/share
    assert s.pnl_at(120) == pytest.approx(800.0)


def test_leg_validation():
    with pytest.raises(ValueError):
        Leg("call", None, 1, 5.0)  # option needs strike
    with pytest.raises(ValueError):
        Leg("call", 100, 1, -5.0)  # premium must be positive


def test_stock_leg_ignores_strike():
    leg = Leg("stock", 999, 1, 50.0)
    assert leg.strike is None
    assert leg.intrinsic(60) == 60.0
