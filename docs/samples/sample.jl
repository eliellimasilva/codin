# Julia sample
greet(name) = "Hello, $name!"

nums = 1:5
even = filter(n -> n % 2 == 0, nums)
println(greet("world"))
println(even)
