// By-value class arguments and other temporaries are destroyed exactly once
// when a call throws: calls through pointers, and calls in conditions, loop
// parts, unbraced bodies, logical operators and statement expressions.
#undef NDEBUG
#include <cassert>
#include <functional>

static int live;
struct T {
  int v;
  T(int x) : v(x) { ++live; }
  T(const T &t) : v(t.v) { ++live; }
  ~T() { --live; v = -1; }
};

int f(T x) { if (x.v > 3) throw x.v; return x.v; }
T make(T x) { if (x.v > 3) throw x.v; return x; }
int ref(const T &x) { if (x.v > 3) throw x.v; return x.v; }
int add(const T &a, int b) { assert(a.v >= 0); return a.v + b; }
struct V {
  virtual ~V() {}
  virtual int f(T x) { if (x.v > 3) throw x.v; return x.v; }
};
struct It {
  int i;
  T t;
  It(int n) : i(n), t(n) {}
  It &operator++() { ++i; return *this; }
  int operator*() const { return i; }
};
bool operator!=(It a, It b) { if (a.i == 9) throw 9; return a.i != b.i; }
struct Range {
  int from, to;
  It begin() const { return It(from); }
  It end() const { return It(to); }
};

int (*volatile pf)(T) = f;
T (*volatile pmake)(T) = make;
int (*volatile pref)(const T &) = ref;
int (V::*volatile pm)(T) = &V::f;
volatile int yes = 1;

#define THROWS(...) do { bool caught = false; assert(live == 0);  \
    try { __VA_ARGS__; } catch (int) { caught = true; }           \
    assert(caught); assert(live == 0); } while (0)
#define RUNS(...) do { assert(live == 0); { __VA_ARGS__; } assert(live == 0); } while (0)

void pointers() {
  V object;
  V *v = &object;
  std::function<int(T)> function = f;
  THROWS(pf(T(5)));
  THROWS(int r = pf(T(1)) + pf(T(5)); (void)r);
  THROWS(pref(T(5)));
  THROWS(T r = pmake(T(5)));
  THROWS(pf(pmake(T(6))));
  THROWS((v->*pm)(T(5)));
  THROWS(v->f(T(5)));
  THROWS(function(T(5)));
  THROWS(T local(1); pf(local); pf(T(5)));
  THROWS(try { pf(T(5)); } catch (long) { });
  RUNS(assert(pf(T(2)) == 2));
}

void statements() {
  int n = 0;
  THROWS(if (f(T(5))) ++n);
  THROWS(if (yes) f(T(5)));
  THROWS(if (!yes) ++n; else f(T(5)));
  THROWS(while (f(T(5))) ++n);
  THROWS(while (yes) f(T(5)));
  THROWS(do ++n; while (f(T(5))));
  THROWS(do f(T(5)); while (yes));
  THROWS(for (; f(T(5)); ) ++n);
  THROWS(for (int i = 0; i < 9; ++i) f(T(i)));
  THROWS(for (int i = 1; ; i += f(T(i))) T(1));
  THROWS(switch (f(T(5))) { case 0: ++n; });
  THROWS(switch (yes) case 1: f(T(5)));
  THROWS(if (int r = f(T(5))) n += r);
  THROWS(while (int r = pf(T(5))) n += r);
  THROWS(for (int i : Range{1, 6}) f(T(i)));
  THROWS(for (int i : Range{7, 12}) n += i);
  RUNS(for (int i : Range{0, 3}) { if (i == 1) continue; f(T(i)); });
  RUNS(for (int i = 0; i < 3; ++i) if (f(T(i)) == 1) break);
}

void operators() {
  bool b = false;
  int n = 0;
  THROWS(b = f(T(0)) || f(T(5)));
  THROWS(b = f(T(0)) || f(T(0)) || pf(T(5)));
  THROWS(b = (f(T(0)) || yes) && pf(T(5)));
  THROWS(b = !(f(T(1)) && f(T(2))) || (f(T(3)) && f(T(4))));
  THROWS(if (f(T(0)) || f(T(5))) ++n);
  THROWS(n = yes ? f(T(5)) : 0);
  THROWS(n = yes ? (f(T(1)) && f(T(5))) : 1);
  RUNS(b = f(T(1)) || f(T(5)); assert(b));
  RUNS(b = f(T(0)) && f(T(5)); assert(!b));
}

void statement_expressions() {
  int n = 0;
  RUNS(n = add(T(1), ({ f(T(2)); 3; })); assert(n == 4));
  THROWS(n = add(T(1), ({ f(T(5)); 3; })));
  THROWS(n = yes ? ({ f(T(1)); f(T(5)); }) : 1);
  THROWS(n = add(T(1), yes ? ({ f(T(5)); 3; }) : 4));
  RUNS(n = yes ? ({ T a(2); f(a); f(T(3)); }) : 1; assert(n == 3));
}

// Static locals shared with a lambda or a local class.
int shared() {
  static int n = 3;
  auto next = [](int k) { return n += k; };
  struct Local { static int next() { return ++n; } };
  next(1);
  n += 10;
  return Local::next();
}

int main() {
  pointers();
  statements();
  operators();
  statement_expressions();
  assert(shared() == 15);
}
