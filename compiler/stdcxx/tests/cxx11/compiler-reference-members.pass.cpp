// Path64: A reference initialized from a reference member names the member's
// object, not the member.
#include <cassert>

struct Item { int value; };
struct Holder {
    Item &item;
    int &count;
    const Holder *self;
    Holder(Item &i, int &c) : item(i), count(c), self(this) {}
};

int use(Holder &h) {
    Item &item = h.item;
    const Item &same = h.self->item;
    int &count = h.count;
    ++count;
    assert(&item == &h.item && &same == &item);
    return item.value * 10 + count;
}

struct Copy {
    Item &item;
    int &value;
    Copy(Holder &h) : item(h.item), value(h.item.value) {}
};

int main() {
    Item a = {4}, b = {5};
    int count = 1;
    Holder h(a, count);
    assert(use(h) == 42 && count == 2);
    Copy c(h);
    c.value = 6;
    assert(a.value == 6 && &c.item == &a);
    Item &chosen = count == 2 ? h.item : b;
    assert(&chosen == &a);
    static Item &lasting = h.item;
    assert(&lasting == &a);
}
