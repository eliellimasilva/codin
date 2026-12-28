// Groovy sample
def greet(name) { "Hello, $name!" }

def nums = (1..5)
def even = nums.findAll { it % 2 == 0 }
println greet("world")
println even
