# R sample
greet <- function(name) {
  paste("Hello,", name)
}

nums <- c(1, 2, 3, 4, 5)
even <- nums[nums %% 2 == 0]
print(greet("world"))
print(even)
