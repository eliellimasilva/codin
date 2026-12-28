; Clojure sample
(defn greet [name]
  (str "Hello, " name "!"))

(def nums (range 1 6))
(def even (filter even? nums))
(println (greet "world"))
(println even)
