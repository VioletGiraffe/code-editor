#' Scale a vector
#'
#' @param x A numeric vector. TODO: handle NA
#' @return The scaled vector.
scale_it <- function(x, center = TRUE, ...) {
  if (is.null(x) || length(x) == 0L) return(NULL)
  m <- mean(x, na.rm = TRUE)
  s <- stats::sd(x)
  (x - m) / s
}

square <- \(x) x^2
library(dplyr)
requireNamespace("utils", quietly = TRUE)
`odd name` <- c(1, 2.5, 1e-3, .5, 0x1F, 0xAp2, 10L, 3i, Inf, NaN, NA_integer_)
x %in% y; x %>% f(); 7 %% 3; x |> sort()
for (i in seq_len(3)) { next } ; while (FALSE) break; repeat { break }
s <- "double \"quoted\" \t \x41 \u{00e9} \U0001F600 \q"
t <- 'single
spanning lines'
r <- r"(raw \n "string" with (parens))"
r2 <- R"---[raw with ]" inside]---"
r3 <- r'{braces}'
f <- function(...) ..1 + ..2
obj@slot; lst$name; a <<- 1; 2 -> b; c ->> d
.hidden <- TRUE; is.na(x); T; F
