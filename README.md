# Singularity starter pack

Fork this repo once per team. It gives you the folders, the GitHub setup and small
programs that already speak both contracts. It has no strategy, matching or quoting
logic: that part has to be your own work.

## Week 0

1. One of you forks this repo and adds the others under Settings > Collaborators.
   Everyone clones that fork.
2. Set `git config user.name` and `git config user.email` to an email verified on
   your GitHub account. Commits under any other email are not credited to you.
3. Fill in the team name in [horizon.yaml](horizon.yaml) and the validators'
   usernames in [.github/CODEOWNERS](.github/CODEOWNERS).
4. Lock `main`: Settings > Rules > Rulesets, require a pull request with one
   approval from a code owner, require the CI checks, and block force pushes.
   A fork does not copy these settings. Also open the Actions tab and enable workflows.
5. Everyone adds their row to [TEAM.md](TEAM.md) through a branch and a pull request.

## What is here

| Path | What it is |
|---|---|
| `data/`, `backtester/`, `exchange/`, `bots/`, `research/` | One folder per component, each with a README to fill in |
| `starters/python`, `r`, `cpp`, `rust` | The same small programs in each language |
| `paper/REPORT.md` | Your paper trading results, in the table layout the mentors check |
| `docs/` | The two specs your programs must follow |
| `horizon.yaml` | Tells Event Horizon how to run your programs |
| `VALIDATION.md` | The validation log |

## The starter programs

| Program | What it does now | You replace |
|---|---|---|
| strategy | Reads `prices.csv`, writes a `weights.csv` of zeros | the zeros |
| engine | Accepts connections, answers `reset`, rejects every order as `not_implemented` | the `handle` function |
| bot | Prints each message type and answers every `step` with `end_step` | what it sends before `end_step` |

There is no backtester program: writing one is your Week 2 build. The engine fails
every matching test on purpose until you write the matching.

### Pick a language

`horizon.yaml` starts out on Python. To start from another language, copy its file
over the top, for example `cp starters/rust/horizon.yaml horizon.yaml`. To mix
languages, combine the lines you need and write one Dockerfile that builds them all.

| Language | You need | Build, from the repo root |
|---|---|---|
| Python | Python 3.11 or newer | nothing to build |
| R | R 4.4, `install.packages("jsonlite")` | nothing to build |
| C++ | CMake and a C++20 compiler | `cmake -S starters/cpp -B build && cmake --build build --config Release` |
| Rust | stable Rust | `cargo build --release --manifest-path starters/rust/Cargo.toml` |

Then move each program into its component folder, update the paths in `horizon.yaml`
and the Dockerfile, and delete the languages you do not use, here and in
`.github/workflows/ci.yml`.

### Try them

In Python, from the repo root. The engine keeps running until you press Ctrl+C.

    python starters/python/strategy.py --data prices.csv --out weights.csv
    python starters/python/engine.py --port 9000

The bot needs a market simulator to connect to, so it does nothing useful on its own.

## Specs

- [Contract 2: the exchange protocol](docs/contract2_v1.md)
- [Backtester rules and command](docs/backtester_spec_v1.md)

---

Before the final submission, replace this README with your own: an architecture
overview, how to reproduce every result from a clean clone, and your resume line.
