#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "spinlock.h"
#include "proc.h"

#define NILOCK  15
#define IQUEUE  16

struct israeli_lock {
  int active;
  int favoritism;           // 0..100
  int held;
  struct proc *owner;
  struct spinlock lock;

  struct proc *waiters[IQUEUE];
  int head;
  int tail;
  int nwait;
};

static struct israeli_lock israeli_locks[NILOCK];

static int
valid_lock_id(int id)
{
  return id >= 0 && id < NILOCK;
}

static int
queue_contains(struct israeli_lock *lk, struct proc *p)
{
  for(int i = 0; i < lk->nwait; i++){
    int idx = (lk->head + i) % IQUEUE;
    if(lk->waiters[idx] == p)
      return 1;
  }
  return 0;
}

static int
queue_push(struct israeli_lock *lk, struct proc *p)
{
  if(lk->nwait >= IQUEUE)
    return -1;
  lk->waiters[lk->tail] = p;
  lk->tail = (lk->tail + 1) % IQUEUE;
  lk->nwait++;
  return 0;
}

static struct proc *
queue_peek(struct israeli_lock *lk, int offset)
{
  if(offset >= lk->nwait)
    return 0;
  return lk->waiters[(lk->head + offset) % IQUEUE];
}

static void
queue_remove(struct israeli_lock *lk, struct proc *p)
{
  struct proc *tmp[IQUEUE];
  int m = 0;

  for(int i = 0; i < lk->nwait; i++){
    int idx = (lk->head + i) % IQUEUE;
    if(lk->waiters[idx] != p)
      tmp[m++] = lk->waiters[idx];
  }
  lk->nwait = m;
  lk->head = 0;
  lk->tail = m % IQUEUE;
  for(int i = 0; i < m; i++)
    lk->waiters[i] = tmp[i];
}

static struct proc *
pick_next(struct israeli_lock *lk, int releaser_gid)
{
  struct proc *fifo;
  struct proc *fav = 0;
  struct proc *chosen;

  if(lk->nwait == 0)
    return 0;

  fifo = queue_peek(lk, 0);
  for(int i = 0; i < lk->nwait; i++){
    struct proc *p = queue_peek(lk, i);
    if(p && p->gid == releaser_gid){
      fav = p;
      break;
    }
  }

  chosen = fifo;
  if(fav && lcg_rand_mod(100) < lk->favoritism)
    chosen = fav;

  if(chosen)
    queue_remove(lk, chosen);
  return chosen;
}

void
israeliinit(void)
{
  for(int i = 0; i < NILOCK; i++){
    struct israeli_lock *lk = &israeli_locks[i];
    initlock(&lk->lock, "israeli");
    lk->active = 0;
    lk->favoritism = 0;
    lk->held = 0;
    lk->owner = 0;
    lk->head = lk->tail = lk->nwait = 0;
  }
}

static int
ilock_acquire(struct israeli_lock *lk)
{
  struct proc *p = myproc();

  acquire(&lk->lock);
  while(1){
    if(!lk->active){
      release(&lk->lock);
      return -1;
    }
    if(!lk->held){
      lk->held = 1;
      lk->owner = p;
      release(&lk->lock);
      return 0;
    }
    if(!queue_contains(lk, p)){
      if(queue_push(lk, p) < 0){
        release(&lk->lock);
        return -1;
      }
    }
    sleep(lk, &lk->lock);
    if(!lk->active){
      release(&lk->lock);
      return -1;
    }
    if(lk->held && lk->owner == p){
      release(&lk->lock);
      return 0;
    }
  }
}

static int
ilock_release(struct israeli_lock *lk)
{
  struct proc *p = myproc();
  struct proc *next;

  acquire(&lk->lock);
  if(!lk->active || !lk->held || lk->owner != p){
    release(&lk->lock);
    return -1;
  }

  next = pick_next(lk, p->gid);
  if(next){
    lk->held = 1;
    lk->owner = next;
  } else {
    lk->held = 0;
    lk->owner = 0;
  }
  release(&lk->lock);

  if(next)
    wakeup(lk);
  return 0;
}

uint64
sys_setgid(void)
{
  int gid;
  struct proc *p = myproc();

  argint(0, &gid);
  if(gid < 0)
    return -1;
  p->gid = gid;
  return 0;
}

uint64
sys_getgid(void)
{
  return myproc()->gid;
}

uint64
sys_israeli_create(void)
{
  int favoritism;

  argint(0, &favoritism);
  if(favoritism < 0 || favoritism > 100)
    return -1;

  for(int i = 0; i < NILOCK; i++){
    struct israeli_lock *lk = &israeli_locks[i];
    acquire(&lk->lock);
    if(!lk->active){
      lk->active = 1;
      lk->favoritism = favoritism;
      lk->held = 0;
      lk->owner = 0;
      lk->head = lk->tail = lk->nwait = 0;
      release(&lk->lock);
      return i;
    }
    release(&lk->lock);
  }
  return -1;
}

uint64
sys_israeli_acquire(void)
{
  int id;

  argint(0, &id);
  if(!valid_lock_id(id))
    return -1;
  return ilock_acquire(&israeli_locks[id]);
}

uint64
sys_israeli_release(void)
{
  int id;

  argint(0, &id);
  if(!valid_lock_id(id))
    return -1;
  return ilock_release(&israeli_locks[id]);
}

uint64
sys_israeli_destroy(void)
{
  int id;
  struct israeli_lock *lk;

  argint(0, &id);
  if(!valid_lock_id(id))
    return -1;
  lk = &israeli_locks[id];

  acquire(&lk->lock);
  if(!lk->active){
    release(&lk->lock);
    return -1;
  }
  if(lk->held){
    release(&lk->lock);
    return -1;
  }
  lk->active = 0;
  lk->head = lk->tail = lk->nwait = 0;
  release(&lk->lock);

  wakeup(lk);
  return 0;
}
