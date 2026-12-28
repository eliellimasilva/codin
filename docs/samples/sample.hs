-- Haskell sample
module Main where

greet :: String -> String
greet name = "Hello, " ++ name

main :: IO ()
main = do
    let nums = [1..5]
    let even = filter even nums
    putStrLn (greet "world")
    print even
