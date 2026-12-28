-- Lua sample
local function greet(name)
    return "Hello, " .. name
end

local nums = {1, 2, 3, 4}
for i, n in ipairs(nums) do
    print(i, n)
end
print(greet("world"))
