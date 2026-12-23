# Backtester spec v1

Status: draft for review by the validator. Check R4 and R5 against Backtesting 101
before publishing. Points marked **(clarified)** settle something the build guide
leaves open and need a mentor's confirmation.

## Command

    ./backtest --prices prices.csv --weights weights.csv --cash 1000000 --cost 0.001 --out equity.csv

| File | Columns |
|---|---|
| `prices.csv` | `date,ticker,open,high,low,close,volume` |
| `weights.csv` | `date,ticker,weight` |
| `equity.csv` | `date,equity`: one row per trading date in `prices.csv`, marked at the close |

Dates are `YYYY-MM-DD`. Input files may start with a UTF-8 byte-order mark and may use
Windows line endings. A `weights.csv` with only a header is valid: equity stays at the
starting cash. A trading date is any date that appears in `prices.csv`.

## Rules

| # | Rule |
|---|---|
| R1 | A weights row dated d is a target decided after the close of d. It executes at the open of the next trading date after d. |
| R2 | A date that appears in `weights.csv` is a rebalance date, and its rows are the full target portfolio. A ticker held but absent from that date's rows has target 0 and is sold. |
| R3 | On dates without a rebalance nothing trades; holdings drift with prices. |
| R4 | At the execution open, V = cash + sum of shares x open. The target for ticker i is w_i x V / open_i shares. Fractional shares are allowed. |
| R5 | Every trade costs `cost` x \|shares traded x open\|, buys and sells alike, taken from cash. |
| R6 | No trade, no cost. A target equal to the current holding produces nothing. |
| R7 | A ticker with no row on the execution date (halted or not yet listed) is not traded that day. It keeps its current shares and its target lapses. |
| R8 | A weights row dated on or after the last price date never executes. |
| R9 | A weights date that is not a trading date executes at the next trading open after it. |
| R10 | Equity on every trading date = cash + sum of shares x close. A ticker without a close that day is marked at its last known close. |
| R11 | Input row order does not matter; the engine sorts by date, then ticker. |
| R12 | Weights are at least 0 and sum to at most 1 per date (tolerance 1e-9). Cash can dip below 0 by at most that rebalance's costs; the engine does not rescale. |

### Clarified

- **R4 with R7:** a held ticker with no row on the execution date is left out of V,
  as in the guide's own loop. Its value cannot be spent that day, so counting it could
  push cash far below 0 and break R12.
- **R1 with R9:** if several weights dates fall before the same open, only the latest
  one executes.
- **R9:** weights dated before the first price date execute at the first open.

## Checking your answer

A test passes when the dates match exactly and every equity value is within 1e-6
relative of the expected one. Each case has 60 seconds.
