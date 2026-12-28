# Elixir sample
defmodule Demo do
  def greet(name), do: "Hello, #{name}!"

  def main do
    nums = 1..5
    even = Enum.filter(nums, fn n -> rem(n, 2) == 0 end)
    IO.puts(greet("world"))
    IO.inspect(even)
  end
end
