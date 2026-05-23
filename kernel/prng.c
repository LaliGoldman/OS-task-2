#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "spinlock.h"

// Linear congruential generator: x_{n+1} = a*x_n + b (mod 2^32)
#define LCG_A 1664525
#define LCG_B 1013904223

static uint lcg_state;
static struct spinlock lcg_lock;

void
prnginit(void)
{
  initlock(&lcg_lock, "lcg");
  lcg_state = 1;
}

void
lcg_srand(uint seed)
{
  acquire(&lcg_lock);
  lcg_state = seed;
  release(&lcg_lock);
}

uint
lcg_rand(void)
{
  uint r;

  acquire(&lcg_lock);
  lcg_state = LCG_A * lcg_state + LCG_B;
  r = lcg_state;
  release(&lcg_lock);
  return r;
}

uint
lcg_rand_mod(uint n)
{
  if(n == 0)
    return 0;
  return lcg_rand() % n;
}

uint64
sys_lcg_srand(void)
{
  int seed;

  argint(0, &seed);
  lcg_srand((uint)seed);
  return 0;
}

uint64
sys_lcg_rand(void)
{
  return lcg_rand();
}
