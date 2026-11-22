// Original: the C++11 red-black tree of map/multimap/set/multiset
// (rw/_c11_tree.h): invariants after random insertion and erasure, hint
// placement of equal keys, allocator-dependent moves and swaps.
#include <map>
#include <set>
#include <string>
#include <utility>
#include <cassert>
#include <cstdlib>
#include <cstddef>

// a stateful allocator: equal only with the same id
template <class T>
struct Id
{
    typedef T value_type;
    int id;
    explicit Id(int i) : id(i) {}
    template <class U> Id(const Id<U>& o) : id(o.id) {}
    T* allocate(std::size_t n) { return static_cast<T*>(::operator new(n * sizeof(T))); }
    void deallocate(T* p, std::size_t) { ::operator delete(p); }
};
template <class T, class U> bool operator==(const Id<T>& a, const Id<U>& b) { return a.id == b.id; }
template <class T, class U> bool operator!=(const Id<T>& a, const Id<U>& b) { return a.id != b.id; }

struct MoveOnly
{
    int v;
    explicit MoveOnly(int x) : v(x) {}
    MoveOnly(MoveOnly&& o) : v(o.v) { o.v = -1; }
    MoveOnly& operator=(MoveOnly&& o) { v = o.v; o.v = -1; return *this; }
    MoveOnly(const MoveOnly&) = delete;
    bool operator<(const MoveOnly& o) const { return v < o.v; }
};

template <class Set>
static void check_order(const Set& s, bool multi)
{
    std::size_t n = 0;
    typename Set::const_iterator prev = s.end();
    for (typename Set::const_iterator i = s.begin(); i != s.end(); ++i, ++n) {
        if (prev != s.end())
            assert(multi ? !(*i < *prev) : *prev < *i);
        prev = i;
    }
    assert(n == s.size());
    // and backwards
    n = 0;
    for (typename Set::const_reverse_iterator i = s.rbegin(); i != s.rend(); ++i)
        ++n;
    assert(n == s.size());
}

int main()
{
    // random insertion and erasure against counts
    {
        std::multiset<int> ms;
        std::set<int> s;
        int count[97] = {0};
        std::srand(7);
        for (int i = 0; i < 40000; ++i) {
            int k = std::rand() % 97;
            switch (std::rand() % 4) {
            case 0: case 1:
                ms.insert(k); s.insert(k); ++count[k];
                break;
            case 2:
                ms.erase(k); s.erase(k); count[k] = 0;
                break;
            default: {
                std::multiset<int>::iterator it = ms.find(k);
                if (it != ms.end()) { ms.erase(it); --count[k]; if (!count[k]) s.erase(k); }
            }
            }
        }
        for (int k = 0; k < 97; ++k) {
            assert(ms.count(k) == std::size_t(count[k]));
            assert(s.count(k) == (count[k] ? 1u : 0u));
        }
        check_order(ms, true);
        check_order(s, false);
    }

    // equal keys: emplace goes after, hints before the hint
    {
        std::multimap<int, int> mm;
        for (int i = 0; i < 5; ++i)
            mm.emplace(1, i);
        int expect = 0;
        for (std::multimap<int, int>::iterator i = mm.begin(); i != mm.end(); ++i)
            assert(i->second == expect++);
        std::multimap<int, int>::iterator h = mm.emplace_hint(mm.begin(), 1, 99);
        assert(h == mm.begin() && h->second == 99);
        h = mm.emplace_hint(mm.end(), 1, 100);
        assert(h->second == 100 && ++h == mm.end());
    }

    // map access and move-only values
    {
        std::map<std::string, MoveOnly> m;
        m.emplace(std::piecewise_construct, std::forward_as_tuple("b"),
                  std::forward_as_tuple(2));
        m.emplace("a", MoveOnly(1));
        assert(m.begin()->first == "a" && m.at("b").v == 2);
        std::map<std::string, int> c;
        c["x"] += 3;
        c["x"] += 4;
        assert(c["x"] == 7 && c.size() == 1);
    }

    // moves and swaps with stateful allocators
    {
        typedef std::map<int, MoveOnly, std::less<int>, Id<std::pair<const int, MoveOnly> > > M;
        M a(Id<std::pair<const int, MoveOnly> >(1));
        for (int i = 0; i < 10; ++i)
            a.emplace(i, MoveOnly(i * 10));
        M b(std::move(a), Id<std::pair<const int, MoveOnly> >(2));   // unequal: element-wise
        assert(b.size() == 10 && a.empty());
        assert(b.find(7)->second.v == 70);
        M c(std::move(b), Id<std::pair<const int, MoveOnly> >(2));   // equal: nodes stolen
        assert(c.size() == 10 && b.empty());
        assert(c.get_allocator().id == 2);
        typedef std::set<int, std::less<int>, Id<int> > S;
        S x(Id<int>(3)), y(Id<int>(3));
        for (int i = 0; i < 5; ++i) x.insert(i);
        x.swap(y);
        assert(x.empty() && y.size() == 5);
        x.insert(42);
        assert(*x.begin() == 42 && *y.rbegin() == 4);
    }

#if __cplusplus >= 201402L
    // heterogeneous lookup
    {
        std::set<std::string, std::less<> > s = {"apple", "pear"};
        assert(s.find("pear") != s.end() && s.count("fig") == 0);
    }
#endif
    return 0;
}
