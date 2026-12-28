// Kotlin sample
data class User(val id: Int, val name: String)

fun greet(u: User): String = "Hello, ${u.name}!"

fun main() {
    val u = User(1, "Ada")
    val nums = listOf(1, 2, 3, 4)
    val even = nums.filter { it % 2 == 0 }
    println(greet(u))
    println(even)
}
