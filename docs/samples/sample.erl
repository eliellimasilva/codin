% Erlang sample
-module(demo).
-export([main/0]).

greet(Name) -> "Hello, " ++ Name.

main() ->
    Nums = lists:seq(1, 5),
    Even = [N || N <- Nums, N rem 2 =:= 0],
    io:format("~s~n", [greet("world")]),
    io:format("~p~n", [Even]).
