#include "stm32u5xx.h"

static volatile uint32_t initial_word = UINT32_C(0x4f425245);
static volatile uint32_t zeroed_word;

/* The vendor startup calls this hook. The reference layout rejects constructors. */
void __libc_init_array(void) {
}

int main(void) {
  zeroed_word += initial_word;

  for (;;) {
    __WFI();
  }
}
