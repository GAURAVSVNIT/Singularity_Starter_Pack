# Contract 1 stub: reads prices.csv and writes a valid weights.csv of zeros.
#
#   Rscript starters/r/strategy.R --data prices.csv --out weights.csv
#
# Run from the repo root. Replace the zeros with your own strategy.

source("starters/r/args.R")
args <- read_args("data", "out")

# UTF-8-BOM drops the byte-order mark Excel adds; na.strings keeps a ticker called NA.
prices <- read.csv(args$data, fileEncoding = "UTF-8-BOM", na.strings = character(),
                   colClasses = c(date = "character", ticker = "character"))
weight <- rep(0, nrow(prices))

out <- file(args$out, "wb")  # binary, so Windows does not write CRLF
writeLines(c("date,ticker,weight", sprintf("%s,%s,%.10f", prices$date, prices$ticker, weight)), out, sep = "\n")
close(out)
