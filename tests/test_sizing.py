import pytest

from myoptions.sizing import fractional_kelly, kelly_binary, kelly_continuous


def test_kelly_binary_even_money():
    # p=0.6, b=1 -> f = (1*0.6 - 0.4)/1 = 0.2
    assert kelly_binary(0.6, 1.0) == pytest.approx(0.2)


def test_kelly_binary_no_edge_is_zero_or_negative():
    assert kelly_binary(0.5, 1.0) == pytest.approx(0.0)
    assert kelly_binary(0.4, 1.0) < 0  # losing bet


def test_kelly_binary_payoff_ratio():
    # p=0.5, b=2 -> f = (2*0.5 - 0.5)/2 = 0.25
    assert kelly_binary(0.5, 2.0) == pytest.approx(0.25)


def test_kelly_continuous():
    assert kelly_continuous(0.08, 0.04) == pytest.approx(2.0)


def test_fractional_kelly_scales_and_clamps():
    assert fractional_kelly(0.4, 0.5) == pytest.approx(0.2)
    # negative full kelly -> floored at 0
    assert fractional_kelly(-0.3, 0.5) == 0.0
    # cap applies
    assert fractional_kelly(4.0, 1.0, cap=1.0) == pytest.approx(1.0)
    # cap disabled
    assert fractional_kelly(4.0, 0.5, cap=None) == pytest.approx(2.0)


def test_validation():
    with pytest.raises(ValueError):
        kelly_binary(1.5, 1.0)
    with pytest.raises(ValueError):
        kelly_binary(0.5, -1.0)
    with pytest.raises(ValueError):
        kelly_continuous(0.1, 0.0)
