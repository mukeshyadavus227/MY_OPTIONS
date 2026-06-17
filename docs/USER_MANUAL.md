# Your Trading Robot — A Plain-English User Manual

Think of this repository as the **instruction kit and control panel for an
automated stock-options trading robot**. It doesn't contain the robot's "brain"
— it borrows a proven one — but it wires everything together, keeps it safe, and
tells it when to wake up and work. Here's everything, explained simply.

> **New here?** The hands-on, step-by-step install guide is
> [`SETUP.md`](SETUP.md). For how the strategy thinks, see
> [`STRATEGY.md`](STRATEGY.md). This document is the friendly overview that ties
> it all together.

---

## 1. The big picture: what is this thing?

You want to earn income from the stock market using an **options strategy called
"the wheel."** Doing it by hand every day is tedious and emotional. So instead,
you hire a robot to do it for you, automatically, once a day.

This repo is the **employment package** for that robot:

- It hires a well-known, battle-tested trading bot called **ThetaGang** (the
  "brain").
- It hires a separate program called **IB Gateway** that connects to your
  broker, **Interactive Brokers (IBKR)** (the "phone line to the stock market").
- It hires a **scheduler** that acts like an alarm clock, telling the bot "time
  to work" every weekday morning.
- It wraps everything in **safety rules** so you don't accidentally lose money
  while testing.

Crucially: **you don't own or modify the robot's brain.** You just download the
official version and plug it in. That keeps things simple — when a better version
comes out, you swap it in with a one-line change.

---

## 2. What is "the wheel" strategy? (the money-making idea)

Imagine you'd be *happy* to own certain stocks (say SPY, QQQ, TLT) but only at a
price you like. The wheel works in two repeating steps:

1. **Get paid to wait to buy.** You promise "I'll buy this stock if it drops to
   $X." Someone pays you cash today for that promise (this is "selling a put").
   If the stock never drops, you keep the cash. If it does drop, you buy the
   stock you wanted anyway — at a discount, plus you kept the cash.

2. **Get paid to wait to sell.** Once you own the stock, you promise "I'll sell
   it if it rises to $Y." Again, someone pays you cash for that promise (this is
   "selling a call"). If it never rises, you keep the cash and the stock. If it
   rises, you sell at a profit, plus you kept the cash.

Then you repeat. Round and round — hence "the wheel." You're essentially
**renting out promises and collecting rent (premium)** every cycle.

**Honest truth (very important):** This is *not* free money. It earns steady
small income in calm or slowly-rising markets, but in a **sudden market crash you
can lose real money** — because you promised to buy stocks that are now falling
fast. The bot has excellent safeguards, but it cannot protect you from a crash.
Only trade money you can afford to commit.

---

## 3. The three workers (how the system runs)

Picture a small office with three employees who never sleep:

| Worker | Real name | Job |
|--------|-----------|-----|
| 📞 **The Phone Operator** | IB Gateway | Stays logged into your broker 24/7, holds the connection open. Sized to be the "heaviest" worker. |
| 🤖 **The Trader** | ThetaGang | Sits idle most of the time. Wakes up once a day, looks at your stocks, places trades, then goes back to sleep. |
| ⏰ **The Alarm Clock** | Ofelia (scheduler) | Every weekday at 10:00 AM, taps the Trader on the shoulder: "Go to work." |

They all run inside **Docker** — think of Docker as identical, sealed lunchboxes
for each worker, so the system runs the same way on any computer. They talk to
each other on a **private internal line** that the outside world can't see.

---

## 4. The files, explained like rooms in a house

| File / Folder | What it is in plain terms |
|---|---|
| **`README.md`** | The "Start Here" poster on the front door — overview, what computer you need, quick-start steps. |
| **`docs/SETUP.md`** | The step-by-step **installation manual** — from a blank server to live trading, in order. The most useful doc for actually getting going. |
| **`docs/STRATEGY.md`** | A plain-English explainer of *how the robot thinks* — when it buys, sells, takes profit, and manages risk. |
| **`docs/ANALYSIS.md`** | A health-check report reviewing the whole repo (security, code quality, config). |
| **`docs/USER_MANUAL.md`** | This document — the friendly overview. |
| **`.env.example`** | A **fill-in-the-blanks form** for your secrets (broker username/password) and settings. You copy it to `.env` and fill it in. |
| **`config/thetagang.toml`** | The robot's **rulebook**: which stocks, how much of each, how aggressive, when to take profit. |
| **`docker-compose.yml`** | The **org chart** — defines the three workers and how they connect. |
| **`thetagang/Dockerfile`** | The recipe for building the Trader's lunchbox (installs ThetaGang). |
| **`thetagang/notify.py`** | A little **text-message assistant** — pings your phone (via Telegram) if a trading run fails. |
| **`scripts/check_no_secrets.py`** | A **security guard** that blocks you from accidentally publishing passwords or account numbers. |
| **`scripts/validate_config.py`** | A **proofreader** that checks your rulebook for mistakes before you deploy. |
| **`.gitignore`** | The **shredder list** — files that must never be saved publicly (passwords, trading history). |
| **`.github/workflows/lint.yml`** | An **automatic inspector** that runs the guard + proofreader every time you save changes online. |

---

## 5. Your safety net (this repo takes safety seriously)

This is the best-engineered part. Multiple layers stop you from hurting yourself:

1. **Paper money first.** Out of the box it uses a **practice account** ("paper
   trading") — fake money, real market. You can't lose a cent.
2. **A "look but don't touch" lock.** A setting called `READ_ONLY_API` starts
   **ON**, meaning the robot can look at the market but is physically blocked
   from placing any order. You only unlock it when you're confident.
3. **Dry run mode.** You can ask the robot "show me what you *would* do" without
   doing anything.
4. **Secrets stay secret.** Your broker password lives in one private file
   (`.env`) that is never published. An automatic guard double-checks this on
   every save.
5. **Your phone stays private.** The optional text alerts have account numbers
   and dollar amounts **blacked out**, so even your notifications don't leak
   sensitive info.
6. **Going live takes deliberate effort.** Switching from practice to real money
   requires changing several settings on purpose — you can't do it by accident.

---

## 6. How you'd actually use it (the journey)

Here's the typical path, start to finish:

1. **Rent a small always-on computer** (a "VPS" — about $5–10/month). It needs to
   stay on 24/7.
2. **Create a special broker login.** IBKR normally requires two-factor codes on
   your phone, which a robot can't answer. So you make a *second*, limited login
   (no money-withdrawal powers, locked to your computer's address, no
   two-factor). The setup guide walks through this.
3. **Fill in the form.** Copy `.env.example` to `.env`, type in your broker
   username/password and preferences.
4. **Write the rulebook.** Edit `config/thetagang.toml` — list your stocks and
   what percentage of your money goes to each (must add up to 100%).
5. **Turn it on in practice mode** and do a **dry run.** You should see your
   account summary and a list of *proposed* trades. Nothing happens for real.
6. **Let it trade on paper money for 1–2 weeks.** Watch it. Make sure it behaves.
7. **Only then, flip to real money** — and start small.

---

## 7. The current rulebook (what it's set to trade today)

The shipped example is deliberately conservative:

- **Portfolio:** 50% SPY, 30% QQQ, 20% TLT (these are big, liquid, well-known
  funds — just examples, not advice).
- **How aggressive:** "Delta 0.3" — roughly a 30% chance any given option
  matters; a fairly cautious setting.
- **Uses half your buying power** (`margin_usage = 0.5`), leaving a cushion.
- **Takes profit early** — closes a trade once it's captured ~90% of the
  possible gain rather than getting greedy.
- **Trades ~45 days out** and rolls forward when ~15 days remain.

---

## 8. The honest pros and cons

**Good for you if:**

- You want **hands-off, unemotional, rule-based** income.
- You already know which stocks you'd be happy to own.
- You can leave money committed and tolerate the occasional bad stretch.

**Be aware:**

- **Crashes hurt.** This strategy's weakness is a fast market drop.
- **Your stock picks matter** — the robot doesn't choose stocks, *you* do. Bad
  picks = bad results.
- **It's a machine with moving parts** — broker logins can be finicky; you'll
  occasionally need to babysit it.
- **Upside is capped** — you trade away the big winners for steady small income.

---

## In one sentence

> This repository is a **safe, well-documented control kit** that hires a proven
> trading robot, plugs it into your broker, and runs a conservative "sell options
> for income" strategy automatically every weekday — with strong guardrails that
> start you on fake money and make you *opt in*, step by step, before any real
> dollars are at risk.

---

> ⚠️ **Not financial advice.** Options trading carries substantial, potentially
> unlimited risk. The symbols and settings shipped here are examples, not
> recommendations. Validate thoroughly on a paper account first. You are
> responsible for every trade this places.
