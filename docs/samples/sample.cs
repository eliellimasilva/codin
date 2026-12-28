// C# sample
using System;
using System.Linq;

class Program {
    static void Main() {
        var nums = new[] { 1, 2, 3, 4, 5 };
        int sum = nums.Where(n => n % 2 == 0).Sum();
        Console.WriteLine($"sum={sum}");
    }
}
