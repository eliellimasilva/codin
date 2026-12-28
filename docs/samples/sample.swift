// Swift sample
struct User { let id: Int; let name: String }

func greet(_ u: User) -> String {
    return "Hello, \(u.name)!"
}

let u = User(id: 1, name: "Ada")
print(greet(u))
