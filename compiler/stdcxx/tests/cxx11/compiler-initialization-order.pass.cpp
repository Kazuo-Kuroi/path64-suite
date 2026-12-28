// Path64: Globals of one file are initialized in the order of their definitions,
// whatever order they were declared in.
#include <cassert>

int order;
struct Step {
    int at;
    Step() : at(order++) {}
};
int mark() { return order++; }

extern Step last, second;
struct Statics { static Step y, x; };
int early() { return last.at + second.at + Statics::x.at; }

Step first;
Step second;
int third = mark();
namespace { Step fourth; }
Step Statics::x;
Step Statics::y;
namespace n { Step seventh; int eighth = mark(); }
Step last;

// enough of them that no accidental order is right
#define ONE(n) extern Step after##n; Step step##n; int plain##n = mark();
#define TEN(n) ONE(n##0) ONE(n##1) ONE(n##2) ONE(n##3) ONE(n##4) \
               ONE(n##5) ONE(n##6) ONE(n##7) ONE(n##8) ONE(n##9)
#define HUNDRED(n) TEN(n##0) TEN(n##1) TEN(n##2) TEN(n##3) TEN(n##4) \
                   TEN(n##5) TEN(n##6) TEN(n##7) TEN(n##8) TEN(n##9)
HUNDRED(1) HUNDRED(2) HUNDRED(3)

int main() {
    int next = 9;
#undef ONE
#define ONE(n) assert(step##n.at == next && plain##n == next + 1); next += 2;
    HUNDRED(1) HUNDRED(2) HUNDRED(3)
    assert(first.at == 0 && second.at == 1 && third == 2 && fourth.at == 3);
    assert(Statics::x.at == 4 && Statics::y.at == 5);
    assert(n::seventh.at == 6 && n::eighth == 7 && last.at == 8);
    assert(early() == 13);
}
