// The predefined byte order macros must exist and agree with memory.

#include <cassert>
#include <cstring>

#if !defined(__BYTE_ORDER__) || !defined(__ORDER_LITTLE_ENDIAN__) || \
    !defined(__ORDER_BIG_ENDIAN__) || !defined(__ORDER_PDP_ENDIAN__)
#error "byte order macros are missing"
#endif

int main() {
  const unsigned value = 0x01020304;
  unsigned char bytes[sizeof value];
  std::memcpy(bytes, &value, sizeof value);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
  assert(bytes[0] == 4 && bytes[3] == 1);
#elif __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
  assert(bytes[0] == 1 && bytes[3] == 4);
#else
#error "unexpected byte order"
#endif
  return 0;
}
