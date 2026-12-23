# Contract 2 server stub: answers every order and cancel with "not_implemented".
#
#   Rscript starters/r/engine.R --port 9000
#
# Run from the repo root. Replace `handle` with your own matching engine. One
# loop serves every connection, so messages are answered one at a time in the
# order they arrive. Note: R listens on every network interface, not only this machine.

library(jsonlite)
source("starters/r/args.R")
port <- as.integer(read_args("port")$port)

MAX_LINE_BYTES <- 4096
seq_no <- 0

to_line <- function(message) toJSON(message, auto_unbox = TRUE, null = "null", digits = NA)

book_update <- function() {
  to_line(list(type = "book_update", seq = seq_no, bids = list(), asks = list(), last_trade = NULL))
}

is_whole <- function(x) {
  # Integers above 2^31 arrive as doubles.
  length(x) == 1 && (is.integer(x) || (is.double(x) && is.finite(x) && x == round(x) && abs(x) >= 2^31))
}

# `line` is raw bytes. Returns the answer to the sender (NULL for a reset) and
# the book_update for everyone.
handle <- function(line) {
  message <- NULL
  if (length(line) < MAX_LINE_BYTES) {
    message <- tryCatch({
      text <- rawToChar(line)
      Encoding(text) <- "UTF-8"
      if (!validUTF8(text)) stop("not UTF-8")
      parse_json(text)
    }, error = function(e) NULL)
  }
  answer <- list(type = "error", reason = "malformed")
  if (is.list(message) && !is.null(names(message))) {
    kind <- message[["type"]]
    tick <- message[["tick"]]
    if (identical(kind, "reset") && (!("tick" %in% names(message)) || (is_whole(tick) && tick %in% c(1, 5, 10)))) {
      seq_no <<- 0
      return(list(answer = NULL, update = book_update()))
    }
    id <- message[["client_id"]]
    if (identical(kind, "new_order") && is.character(id) && nchar(id) >= 1 && nchar(id) <= 32) {
      answer <- list(type = "ack", `for` = "new_order", client_id = id,
                     status = "rejected", reason = "not_implemented")
    } else if (identical(kind, "cancel") && is_whole(message[["order_id"]])) {
      answer <- list(type = "ack", `for` = "cancel", order_id = message[["order_id"]],
                     status = "rejected", reason = "not_implemented")
    }
  }
  seq_no <<- seq_no + 1
  list(answer = to_line(answer), update = book_update())
}

send <- function(connection, line) {
  # A client that has gone is dropped by the read loop.
  tryCatch(writeLines(line, connection, sep = "\n", useBytes = TRUE), error = function(e) NULL, warning = function(w) NULL)
}

NEWLINE <- as.raw(10)
server <- serverSocket(port)
clients <- list()  # each: connection, buffer
repeat {
  ready <- socketSelect(c(list(server), lapply(clients, `[[`, "connection")))
  gone <- integer()
  for (i in seq_along(clients)) {
    if (!ready[i + 1]) next
    data <- tryCatch(readBin(clients[[i]]$connection, "raw", 65536), error = function(e) raw(), warning = function(w) raw())
    if (length(data) == 0) {
      gone <- c(gone, i)
      next
    }
    buffer <- c(clients[[i]]$buffer, data)
    start <- 1
    for (end in which(buffer == NEWLINE)) {
      result <- handle(buffer[seq_len(end - start) + start - 1])
      start <- end + 1
      if (!is.null(result$answer)) send(clients[[i]]$connection, result$answer)
      for (client in clients) send(client$connection, result$update)
    }
    clients[[i]]$buffer <- buffer[seq_len(length(buffer) - start + 1) + start - 1]
  }
  for (i in rev(gone)) {
    close(clients[[i]]$connection)
    clients[[i]] <- NULL
  }
  if (ready[1]) {
    connection <- socketAccept(server, blocking = FALSE, open = "r+b", options = "no-delay")
    clients[[length(clients) + 1]] <- list(connection = connection, buffer = raw())
  }
}
