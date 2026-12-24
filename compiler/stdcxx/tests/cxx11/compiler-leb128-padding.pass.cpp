// The assembler sizes a LEB128 number while jumps and alignment still change.
// A number that ends up smaller than its field is padded after the value, not
// before: exception tables consist of such label differences, and a wrong one
// makes a throw call std::terminate.
#undef NDEBUG
#include <cassert>

#if defined(__x86_64__) && defined(__linux__)
extern const unsigned char leb_values[] __asm__("leb_values") __attribute__((visibility("hidden")));
extern const int leb_expected[] __asm__("leb_expected") __attribute__((visibility("hidden")));

static long read(const unsigned char *&p, bool is_signed) {
  unsigned long value = 0;
  unsigned shift = 0;
  unsigned char byte;
  do {
    byte = *p++;
    if (shift < 64) value |= (unsigned long)(byte & 0x7f) << shift;
    shift += 7;
  } while (byte & 0x80);
  if (is_signed && (byte & 0x40) && shift < 64) value |= ~0UL << shift;
  return (long)value;
}

int main() {
  // (in other sections, never executed)
  asm(".pushsection .text.leb_padding,\"ax\",@progbits\n"
      ".p2align 5\n"
      "jne .Lleb_b\n"
      ".skip 59\n"
      ".Lleb_a:\n"
      ".skip 120\n"
      ".p2align 4\n"
      ".Lleb_b:\n"
      ".popsection\n"
      ".pushsection .text.leb_padding2,\"ax\",@progbits\n"
      ".p2align 5\n"
      ".Lleb_c:\n"
      "jmp .Lleb_c\n"
      ".Lleb_d:\n"
      ".skip 125\n"
      ".p2align 5,,15\n"
      ".skip 2\n"
      ".Lleb_e:\n"
      ".popsection\n"
      ".pushsection .rodata.leb_padding,\"a\",@progbits\n"
      ".p2align 2\n"
      "leb_values:\n"
      ".uleb128 .Lleb_b-.Lleb_a\n"
      ".sleb128 .Lleb_a-.Lleb_b\n"
      ".uleb128 .Lleb_e-.Lleb_d\n"
      ".sleb128 .Lleb_d-.Lleb_e\n"
      ".p2align 2\n"
      "leb_expected:\n"
      ".long .Lleb_b-.Lleb_a\n"
      ".long .Lleb_a-.Lleb_b\n"
      ".long .Lleb_e-.Lleb_d\n"
      ".long .Lleb_d-.Lleb_e\n"
      ".popsection\n");
  const unsigned char *p = leb_values;
  for (int i = 0; i < 4; ++i)
    assert(read(p, i & 1) == leb_expected[i]);
}
#else
int main() {}
#endif
