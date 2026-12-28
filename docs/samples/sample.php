<?php
// PHP sample
function greet(string $name): string {
    return "Hello, $name!";
}
$nums = [1, 2, 3, 4];
$even = array_filter($nums, fn($n) => $n % 2 === 0);
echo greet("world");
