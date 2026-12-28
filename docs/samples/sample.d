// D sample
import std.stdio;

void main() {
    int[] nums = [1, 2, 3, 4];
    int sum;
    foreach (n; nums) { sum += n; }
    writeln("sum=", sum);
}
