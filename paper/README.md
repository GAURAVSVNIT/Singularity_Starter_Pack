# Paper trading

From the first day of Week 4 until the presentation, run your strategy after the close of
every trading day and commit what it decided. The trades fill on paper at the next open.

## What to commit each day

One folder per trading day, named after that day:

    paper/2027-01-12/
      prices_used.csv
      weights.csv
      run.json

| File | What it holds |
|---|---|
| `prices_used.csv` | The exact prices the strategy ran on. The last date is the folder's date |
| `weights.csv` | The strategy's output. The rows for the folder's date are the new target; no rows for that date means you hold what you have |
| `run.json` | When you ran it, and the commit of the code you ran |

`run.json` looks like this:

    {"run_at": "2027-01-12T17:40:00+05:30", "commit": "0123456789abcdef0123456789abcdef01234567"}

Commit and push your code first, then run it and use the hash that `git rev-parse HEAD` prints.

## When to push

After 15:30 IST on the trading day and before 09:15 IST on the next trading day. Push to
your default branch (`main`): entries on other branches are not seen. The mentors record
what is there before each open, so a late entry cannot be accepted afterwards.

## What the mentors check

- There is an entry for every trading day.
- It was pushed in time, and `weights.csv` has not changed since. Do not edit old entries.
- Your code at that commit, run on `prices_used.csv`, gives the same weights again.
- The closes in `prices_used.csv` agree with the mentors' prices.
- The equity in [REPORT.md](REPORT.md) is right.
