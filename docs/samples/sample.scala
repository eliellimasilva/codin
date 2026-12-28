// Scala sample
object Demo {
  def greet(name: String): String = s"Hello, $name!"

  def main(args: Array[String]): Unit = {
    val nums = List(1, 2, 3, 4, 5)
    val even = nums.filter(_ % 2 == 0)
    println(greet("world"))
    println(even)
  }
}
