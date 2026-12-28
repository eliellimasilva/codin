// C++ sample
#include <iostream>
#include <vector>

class Widget {
public:
    Widget(int v) : value(v) {}
    int get() const { return value; }
private:
    int value;
};

int main() {
    std::vector<Widget> items;
    items.emplace_back(42);
    for (const auto &w : items) {
        std::cout << w.get() << std::endl;
    }
    return 0;
}
