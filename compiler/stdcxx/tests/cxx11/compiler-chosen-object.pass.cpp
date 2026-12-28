// Path64: A pointer to member applied to the object chosen or assigned by an
// expression.
#include <cassert>

struct Part { int a, b; };
struct Whole { Part x, y; };
int steps;
Part &same(Part &p) { ++steps; return p; }

int pick(Whole &v, Whole &w, int k, int Part::*m) {
    return (k ? v : w).y.*m;
}
void put(Whole &v, Whole &w, int k, Part Whole::*m, int value) {
    ((k ? v : w).*m).a = value;
}
int *assigned(Part &to, const Part &from, int Part::*m) {
    return &((same(to) = from).*m);
}
int *after(Part *p, int Part::*m) {
    return &((++steps, (++steps, *p)).*m);
}

int main() {
    Whole v = {{1, 2}, {3, 4}}, w = {{5, 6}, {7, 8}};
    assert(pick(v, w, 1, &Part::b) == 4 && pick(v, w, 0, &Part::a) == 7);
    put(v, w, 0, &Whole::y, 70);
    assert(w.y.a == 70 && v.y.a == 3);
    assert(assigned(v.x, w.x, &Part::b) == &v.x.b && v.x.b == 6 && steps == 1);
    assert(after(&w.y, &Part::b) == &w.y.b && steps == 3);
}
