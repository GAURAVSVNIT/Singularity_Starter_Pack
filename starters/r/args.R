# Reads "--name value" pairs from the command line.
read_args <- function(...) {
  given <- commandArgs(trailingOnly = TRUE)
  values <- list()
  for (name in c(...)) {
    at <- match(paste0("--", name), given)
    if (is.na(at) || at == length(given)) stop("missing --", name, call. = FALSE)
    values[[name]] <- given[at + 1]
  }
  values
}
