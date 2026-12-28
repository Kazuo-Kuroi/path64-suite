// Path64: A byte loaded once as unsigned and once as signed is loaded early, for
// both uses, and converted twice when it is saved (default front end, -O3).
#include <cassert>

struct Fields {
    int k : 9;
    long f0 : 23;
    unsigned short f1 : 3;
    signed char f2 : 4;
};
Fields other = {-1, -1, 1, 1};
int sum;

__attribute__((noinline)) void show(Fields *p) {
    sum = sum * 31 + p->k;
    sum = sum * 31 + int(p->f0);
    sum = sum * 31 + p->f1;
    sum = sum * 31 + p->f2;
}

__attribute__((noinline)) int change(Fields *p, int n) {
    Fields x = *p, a[2];
    a[0] = x;
    a[1] = other;
    if (138 * a[n & 1].f0)
        a[n & 1].f1++;
    else
        x = *p;
    int h = a[n & 1].k = n * 5;
    h = h * 31 + (a[n & 1].f2 = -3);
    show(&x);
    show(a);
    show(a + 1);
    assert(a[n & 1].f1 == ((n & 1) ? 2 : (p->f0 ? (p->f1 + 1) % 8 : p->f1)));
    assert(a[n & 1].f2 == -3 && a[!(n & 1)].f2 == ((n & 1) ? p->f2 : 1));
    return h;
}

int main() {
    Fields one = {5, 0, 7, -8}, two = {-6, 12, 7, 7};
    for (int n = 0; n < 4; ++n) {
        assert(change(&one, n) == n * 5 * 31 - 3);
        assert(change(&two, n) == n * 5 * 31 - 3);
    }
}
