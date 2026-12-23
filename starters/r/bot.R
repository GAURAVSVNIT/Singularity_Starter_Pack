# Contract 2 client stub: prints each message type and ends every step.
#
#   Rscript starters/r/bot.R --host 127.0.0.1 --port 9100
#
# Run from the repo root. Send your orders before `end_step`, at most 5
# messages per step.

library(jsonlite)
source("starters/r/args.R")
args <- read_args("host", "port")

connection <- socketConnection(args$host, as.integer(args$port), blocking = TRUE, open = "r+b",
                               timeout = 3600, options = "no-delay")
while (length(line <- readLines(connection, n = 1)) > 0) {
  message <- parse_json(line)
  cat(message$type, "\n", sep = "")
  flush(stdout())
  if (message$type == "step") {
    writeLines(toJSON(list(type = "end_step", n = message$n), auto_unbox = TRUE), connection, sep = "\n")
  } else if (message$type == "session_end") {
    break
  }
}
close(connection)
