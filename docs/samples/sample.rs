// Rust sample
fn main() {
    let nums = vec![1, 2, 3, 4];
    let sum: i32 = nums.iter().filter(|n| *n % 2 == 0).sum();
    println!("sum={}", sum);
}
