#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "riscv.h"     
#include "defs.h"

#define A 1664525
#define B 1013904223

static struct spinlock random_lock;
static uint random_state;

void
random_init()
{
  initlock(&random_lock, "random lock");
  random_state = 0;
}

void lcg_srand(uint seed) {
    acquire(&random_lock);
    random_state = seed;
    release(&random_lock);
}

uint lcg_rand(void) {
    uint result;
    acquire(&random_lock);
    result = random_state;
    result =  (A * random_state + B);
    random_state = result;
    release(&random_lock);
    return result;
}

