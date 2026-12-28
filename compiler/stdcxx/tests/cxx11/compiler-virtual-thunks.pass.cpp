// Path64: overriding functions that return a derived class, and the virtual
// tables used while an object with a virtual base is destroyed.
#include <cassert>

struct Left { int l; virtual ~Left() {} };
struct Right { int r; virtual ~Right() {} };
struct Both : Left, Right { int z; };
struct Maker {
    virtual Right *make(int) { return 0; }
    virtual Right &same() = 0;
    virtual ~Maker() {}
};
struct Other { int o; virtual int id() { return o; } virtual ~Other() {} };
struct BothMaker : Other, Maker {
    Both both;
    Both *make(int want) { return want ? &both : 0; }
    Both &same() { return both; }
};
__attribute__((noinline)) Right *make(Maker &m, int want) { return m.make(want); }
__attribute__((noinline)) Right &same(Maker &m) { return m.same(); }

struct Virtual { int v; virtual ~Virtual() {} };
struct VirtualLeft : Left, virtual Virtual { int x; };
struct VirtualMaker { virtual Virtual *make() { return 0; } virtual ~VirtualMaker() {} };
struct VirtualLeftMaker : VirtualMaker {
    VirtualLeft object;
    VirtualLeft *make() { return &object; }
};
__attribute__((noinline)) Virtual *make(VirtualMaker &m) { return m.make(); }

int log;
struct Root { virtual int name() { return 1; } virtual ~Root(); };
struct Top : Root { int t; };
__attribute__((noinline)) void note(Root *r) { log = log * 10 + r->name(); }
Root::~Root() { note(this); }
struct Middle : virtual Top {
    int m;
    int name() { return 2; }
    ~Middle() { note(this); }
};
struct Member { Root *r; Member(Root *p) : r(p) {} ~Member() { note(r); } };
struct Bottom : Left, Middle {
    Member member;
    Bottom() : member(this) {}
    int name() { return 3; }
    ~Bottom() { note(this); }
};

int main() {
    BothMaker maker;
    maker.both.r = 77;
    assert(make(maker, 0) == 0);
    assert(make(maker, 1) == static_cast<Right *>(&maker.both) && make(maker, 1)->r == 77);
    assert(&same(maker) == static_cast<Right *>(&maker.both));
    VirtualLeftMaker vm;
    vm.object.v = 5;
    assert(make(vm) == static_cast<Virtual *>(&vm.object) && make(vm)->v == 5);
    { Bottom b; }
    assert(log == 3321);
    return 0;
}
