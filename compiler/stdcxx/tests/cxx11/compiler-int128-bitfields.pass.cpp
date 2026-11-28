#include <cassert>

#if defined(__SIZEOF_INT128__) && defined(__x86_64__)

using U = unsigned __int128;
using I = __int128;
struct Fields {
  unsigned prev : 4;
  U value : 106;
  I negative : 66;
  unsigned end : 3;
};
static constexpr U bit = U(1) << 100;
static constexpr Fields frozen = {13, bit | 40, -(I(1) << 64), 7};
static Fields fields = frozen;
static int evaluated;

static Fields &get() {
    ++evaluated;
    return fields;
}
struct Initializer {
  unsigned prefix : 7;
  U payload : 110;
  unsigned suffix : 7;
  explicit Initializer(U value) : prefix(87), payload(value), suffix(105) {}
};
#ifdef __PATHCC__
static int conditions;
static int narrow_addresses;
static int updates;

struct Narrow {
  unsigned left : 3;
  U value : 7;
  I signed_value : 6;
  unsigned right : 4;
} __attribute__((packed));

static bool choose(bool first) {
  ++conditions;
  return first;
}

static Narrow &narrow_address(Narrow &value) {
  ++narrow_addresses;
  return value;
}

static U increment() {
  ++updates;
  return 5;
}

struct Temporary {
  static int constructed;
  static int destroyed;
  Temporary() { ++constructed; }
  ~Temporary() { ++destroyed; }
};
int Temporary::constructed;
int Temporary::destroyed;

static Narrow &borrow(const Temporary &, Narrow &narrow) {
  return narrow;
}

static void check_conditional_updates() {
  Fields local = frozen;
  Narrow narrow = {5, 126, -1, 11};
  U ordinary = bit | 24;

  // Load the old value once and store with the selected field's width.
  assert((choose(false) ? local.value : narrow_address(narrow).value)++ == 126);
  assert(conditions == 1 && narrow_addresses == 1 && narrow.value == 127);
  assert(((choose(false) ? local.value : narrow_address(narrow).value) += increment()) == 4);
  assert(conditions == 2 && narrow_addresses == 2 && updates == 1);
  assert(narrow.value == 4 && narrow.left == 5 && narrow.right == 11);
  assert(local.value == (bit | 40));

  // A chained update must reuse the selected lvalue and its bit offset.
  (((choose(true) ? local.value : narrow_address(narrow).value) = bit | 8) ^= 3) += 2;
  assert(conditions == 3 && narrow_addresses == 2 && local.value == (bit | 13));

  // Both a nested conditional and a full-width scalar can be alternatives.
  assert(++(choose(true) ? (choose(false) ? local.value : narrow_address(narrow).value)
                         : ordinary) == 5);
  assert(conditions == 5 && narrow_addresses == 3 && ordinary == (bit | 24));
  (choose(false) ? narrow_address(narrow).value : ordinary) = bit | 30;
  assert(conditions == 6 && narrow_addresses == 3 && ordinary == (bit | 30));

  assert((--(choose(false) ? local.negative : narrow.signed_value)) == -2);
  assert(local.negative == -(I(1) << 64) && narrow.signed_value == -2);

  ((choose(true) ? (++updates, local.value) : narrow_address(narrow).value) = bit | 8)++;
  assert(updates == 2 && narrow_addresses == 3 && local.value == (bit | 9));
  assert(narrow.value == 5 && narrow.left == 5 && narrow.right == 11);

  (choose(true) ? local.value : borrow(Temporary(), narrow).value) += 1;
  assert(Temporary::constructed == 0 && Temporary::destroyed == 0);
  (choose(false) ? local.value : borrow(Temporary(), narrow).value) += 1;
  assert(Temporary::constructed == 1 && Temporary::destroyed == 1);
  assert(local.value == (bit | 10) && narrow.value == 6);
}
#endif

int main() {
  assert(fields.prev == 13 && fields.value == (bit | 40) &&
         fields.negative == -(I(1) << 64) && fields.end == 7);
  assert(((get().value = bit | 3) += 2) == (bit | 5));
  assert(evaluated == 1);
  assert((++get().value = bit | 7) == (bit | 7));
  assert(evaluated == 2);
  assert(get().value++ == (bit | 7));
  assert(evaluated == 3 && fields.value == (bit | 8));
  Initializer item(bit | 9);
  assert(item.payload == (bit | 9));
  assert(item.prefix == 87 && item.suffix == 105);
  const U &ref = item.payload;
  assert(ref == (bit | 9));
  assert((evaluated == 3 ? fields.value : item.payload) == (bit | 8));
#ifdef __PATHCC__
  // Exercise psclang's conditional lvalue assignment.
  Fields other = frozen;
  (evaluated == 3 ? fields.value : other.value) = bit | 12;
  assert(other.value == (bit | 40));
  assert(fields.value == (bit | 12) && item.payload == (bit | 9));
  check_conditional_updates();
#endif
  return 0;
}

#else
int main() {}
#endif
