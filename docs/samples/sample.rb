# Ruby sample
def greet(name)
  "Hello, #{name}!"
end

nums = [1, 2, 3, 4, 5]
even = nums.select { |n| n.even? }
puts greet("world")
puts even.inspect
