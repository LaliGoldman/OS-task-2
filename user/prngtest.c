#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(void)
{
  lcg_srand(42);
  printf("lcg_rand: %d\n", lcg_rand());
  printf("lcg_rand: %d\n", lcg_rand());
  printf("lcg_rand_mod(4): %d\n", lcg_rand_mod(4));
  exit(0);
}
