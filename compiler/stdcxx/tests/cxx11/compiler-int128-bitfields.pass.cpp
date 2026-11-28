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
#endif
  return 0;
}

#else
int main() {}
#endif
