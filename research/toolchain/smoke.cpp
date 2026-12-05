static_assert(sizeof(int) == 4 && sizeof(long) == 4 && sizeof(void*) == 4, "32-bit ABI");
// Deliberately exercises data, BSS, pointers, external calls and integer helpers.
extern "C" {
// Guessed source for the upstream four-byte fm2op_destroy leaf.
int xy_destroy(void*) { return 0; }
int xy_bias = 7;
int xy_state;
const int xy_table[] = {3, 5, 11, 17};
int* xy_pointer = &xy_bias;
__attribute__((noinline)) int xy_add(int a, int b, int c) { return a + b + c; }
__attribute__((noinline)) int xy_signed(int a, int b) { return a / b; }
__attribute__((noinline)) unsigned xy_unsigned(unsigned a, unsigned b) { return a / b; }
__attribute__((noinline)) int xy_mod(int a, int b) { return a % b; }
int xy_entry(int a, int b) {
  xy_state = xy_add(a, b, *xy_pointer);
  return xy_signed(a, b) + xy_unsigned((unsigned)a, (unsigned)b)
      + xy_mod(a, b) + xy_table[(unsigned)a & 3] + xy_state;
}
}
