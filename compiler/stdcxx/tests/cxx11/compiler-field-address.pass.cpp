// Path64: &(*p).field is the address of the field, for pointers, iterators and
// functions that return references.
#include <cassert>
#include <cstddef>
#include <set>
#include <vector>

struct Pair { int x, y; };
struct Record {
    void *head;
    Pair pair;
    int list[3];
    Pair pairs[2];
};

struct Iterator {
    Record *at;
    Record &operator*() const { return *at; }
};

Record &same(Record &r) { return r; }

template <class I> void check(I i, Record *r) {
    Pair *pair = &(*i).pair;
    int *y = &(*i).pair.y;
    int *item = &(*i).list[2];
    int (*list)[3] = &(*i).list;
    assert(pair == &r->pair && y == &r->pair.y);
    assert(item == r->list + 2 && list == &r->list);
    assert(&(*i).pairs[1].y == &r->pairs[1].y);
    assert((&(*i).pair)->x == 5);
}

// the element's own size is copied, though the store's address is that
// of the array
void first(Record &r, const Pair &p) { (r.pairs + 1)[-1] = p; }

struct Path {
    int id;
    std::set<int> blocks;
    explicit Path(int i) : id(i) {}
};

int main() {
    Record r = {0, {5, 6}, {1, 2, 3}, {{7, 8}, {9, 10}}};
    Iterator i = {&r};
    check(&r, &r);
    check(i, &r);
    assert(&same(r).pair.y == &r.pair.y);

    Pair p = {20, 21};
    first(r, p);
    assert(r.pairs[0].x == 20 && r.pairs[0].y == 21);
    assert(r.pairs[1].x == 9 && r.pairs[1].y == 10);

    std::set<int> add;
    add.insert(3);
    add.insert(4);
    std::vector<Path> paths(2, Path(1));
    for (std::vector<Path>::iterator q = paths.begin(); q != paths.end(); ++q) {
        std::set<int> *blocks = &(*q).blocks;
        (*blocks).insert(add.begin(), add.end());
    }
    assert(paths[0].id == 1 && paths[1].blocks.size() == 2);
}
