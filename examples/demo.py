"""End-to-end demo of the myoptions toolkit. Run: python examples/demo.py"""

from myoptions import black_scholes as bs
from myoptions import greeks as g
from myoptions import strategies as st
from myoptions.gex import ChainRow, compute_gex, gamma_flip
from myoptions.implied_vol import implied_vol
from myoptions.sizing import fractional_kelly, kelly_binary


def main() -> None:
    S, K, t, r, sigma = 100.0, 100.0, 30 / 365, 0.05, 0.20

    print("== Pricing & Greeks (30d ATM call) ==")
    px = bs.price(S, K, t, r, sigma, "call")
    print(f"price = {px:.4f}")
    for name, val in g.all_greeks(S, K, t, r, sigma, "call").items():
        print(f"  {name:6s} = {val:+.6f}")

    print("\n== Implied vol round-trip ==")
    print(f"iv from price {px:.4f} = {implied_vol(px, S, K, t, r, 'call'):.4f}")

    print("\n== Iron condor ==")
    ic = st.iron_condor(90, 0.5, 95, 1.5, 105, 1.5, 110, 0.5)
    res = ic.analyze(spot_min=70, spot_max=130)
    print(f"credit={-res.net_debit:.0f} max_profit={res.max_profit:.0f} "
          f"max_loss={res.max_loss:.0f} breakevens={res.breakevens}")

    print("\n== Gamma exposure ==")
    chain = [
        ChainRow(95, "put", 5000, 0.25, 0.05),
        ChainRow(105, "call", 5000, 0.25, 0.05),
    ]
    print(f"total GEX @100 = {compute_gex(chain, 100).total:,.0f}")
    print(f"gamma flip     = {gamma_flip(chain, 80, 120):.2f}")

    print("\n== Position sizing ==")
    f = kelly_binary(0.6, 1.0)
    print(f"full kelly={f:.3f}  half kelly={fractional_kelly(f, 0.5):.3f}")


if __name__ == "__main__":
    main()
