#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(void)
{
  printf("=== Random Number Generator Test ===\n\n");

  // Test 1: Same seed produces same sequence
  printf("Test 1: Same seed produces same sequence\n");
  lcg_srand(1);
  int a1 = lcg_rand();
  int a2 = lcg_rand();
  int a3 = lcg_rand();

  lcg_srand(1);
  int b1 = lcg_rand();
  int b2 = lcg_rand();
  int b3 = lcg_rand();

  printf("  Sequence 1: %d, %d, %d\n", a1, a2, a3);
  printf("  Sequence 2: %d, %d, %d\n", b1, b2, b3);

  if(a1 == b1 && a2 == b2 && a3 == b3)
    printf("  PASS: Sequences match!\n\n");
  else
    printf("  FAIL: Sequences differ!\n\n");

  // Test 2: Different seeds produce different values
  printf("Test 2: Different seeds produce different values\n");
  lcg_srand(1);
  int x = lcg_rand();

  lcg_srand(42);
  int y = lcg_rand();

  printf("  Seed 1 first value:  %d\n", x);
  printf("  Seed 42 first value: %d\n", y);

  if(x != y)
    printf("  PASS: Different values!\n\n");
  else
    printf("  FAIL: Same values!\n\n");

  // Test 3: Multiple calls produce different numbers
  printf("Test 3: Multiple calls produce different numbers\n");
  lcg_srand(123);
  int different = 0;
  int prev = lcg_rand();
  printf("  Generated: %d\n", prev);

  for(int i = 0; i < 5; i++){
    int curr = lcg_rand();
    printf("  Generated: %d\n", curr);
    if(curr != prev)
      different = 1;
    prev = curr;
  }

  if(different)
    printf("  PASS: Numbers are changing!\n\n");
  else
    printf("  FAIL: All numbers the same!\n\n");

  // Test 4: assignment seed 42 sequence
  printf("Test 4: Assignment seed 42\n");
  lcg_srand(42);
  printf("  lcg_rand: %d (expect 1083814273)\n", lcg_rand());
  printf("  lcg_rand: %d (expect 378494188)\n", lcg_rand());
  printf("  lcg_rand_mod(4): %d (expect 3)\n", lcg_rand_mod(4));

  printf("\n=== All tests completed! ===\n");
  exit(0);
}
