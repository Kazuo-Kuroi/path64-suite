// Path64: Built-in functions whose arguments are calls, within a region that has
// something to destroy.
#include <cassert>
#include <cmath>
#include <cstring>

int live;
struct Guard {
    Guard() { ++live; }
    ~Guard() { --live; }
};
struct Bad {};

struct Entry {
    const char *text;
    double number;
    bool fails;
    const char *name() const { return text; }
    std::size_t size() const { return 3; }
    const char *checked() const { if (fails) throw Bad(); return text; }
    double value() const { if (fails) throw Bad(); return number; }
};

__attribute__((noinline)) int compare(const Entry &a, const Entry &b) {
    Guard g;
    return std::strcmp(a.name(), b.name()) < 0 ? 1
              : std::strcmp(a.checked(), b.checked()) > 0 ? 2 : 3;
}
__attribute__((noinline)) int length(const Entry &a) {
    Guard g;
    return int(std::strlen(a.checked())) * 10 + int(std::strlen(a.name()));
}
__attribute__((noinline)) int same(const Entry &a, char *to) {
    Guard g;
    int n = int(std::strlen(a.name()));
    n += int(std::strlen(a.checked())) * 10;
    if (std::memcmp(a.checked(), a.name(), a.size())) n = 0;
    return n + static_cast<char *>(std::memcpy(to, a.checked(), a.size()))[1];
}
__attribute__((noinline)) double root(const Entry &a) {
    Guard g;
    return std::sqrt(a.value()) + std::fabs(a.value());
}
__attribute__((noinline)) int count(const Entry *e, int n) {
    int k = 0;
    for (int i = 0; i < n; ++i) {
        Guard g;
        if (std::strcmp(e[i].checked(), "b") < 0 && std::strlen(e[i].checked()) == 3)
            k += std::strcmp(e[i].checked(), e[0].checked()) ? 1 : 10;
    }
    return k;
}

int main() {
    Entry a = {"abc", 16, false}, b = {"abd", 25, false}, c = {"zz", 1, true};
    assert(compare(a, b) == 1 && compare(b, a) == 2 && compare(a, a) == 3);
    assert(length(a) == 33 && root(a) == 20);
    char to[4];
    assert(same(a, to) == 33 + 'b' && to[2] == 'c');
    Entry list[3] = {a, b, a};
    assert(count(list, 3) == 21);
    int caught = 0;
    try { compare(c, a); } catch (Bad &) { ++caught; }
    try { length(c); } catch (Bad &) { ++caught; }
    try { root(c); } catch (Bad &) { ++caught; }
    assert(caught == 3 && live == 0);
}
