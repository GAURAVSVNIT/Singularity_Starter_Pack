"""Contract 1 stub: reads prices.csv and writes a valid weights.csv of zeros.

    python strategy.py --data prices.csv --out weights.csv

Replace the zeros with your own strategy.
"""

import argparse
import csv


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", required=True)
    parser.add_argument("--out", required=True)
    args = parser.parse_args()

    # utf-8-sig drops the byte-order mark Excel adds.
    with open(args.data, newline="", encoding="utf-8-sig") as file:
        prices = list(csv.DictReader(file))

    with open(args.out, "w", newline="", encoding="utf-8") as file:
        writer = csv.writer(file, lineterminator="\n")
        writer.writerow(["date", "ticker", "weight"])
        for row in prices:
            writer.writerow([row["date"], row["ticker"], 0])


if __name__ == "__main__":
    main()
