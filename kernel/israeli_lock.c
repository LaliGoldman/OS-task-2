#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

#define MAX_LOCKS 15
#define MAX_WAITING 16

struct israeli_lock {
  int active;              
  int locked;              
  int favoritism;          
  struct spinlock lk;      
  int queue[MAX_WAITING];  
  int queue_size;          
  int holder_pid;          
  int holder_gid;          
};

struct israeli_lock locks[MAX_LOCKS];

void
israeli_lock_init(void)
{
  for (int i = 0; i < MAX_LOCKS; i++) {
    initlock(&locks[i].lk, "israeli");
    locks[i].active = 0;
    locks[i].locked = 0;
    locks[i].favoritism = 0;
    locks[i].queue_size = 0;
    locks[i].holder_pid = -1;
    locks[i].holder_gid = -1;
  }
}

int
israeli_create(int favoritism)
{
  for (int i = 0; i < MAX_LOCKS; i++) {
    acquire(&locks[i].lk);
    if (locks[i].active == 0) {
      locks[i].active = 1;
      locks[i].locked = 0;
      locks[i].favoritism = favoritism;
      locks[i].queue_size = 0;
      locks[i].holder_pid = -1;
      locks[i].holder_gid = -1;
      release(&locks[i].lk);
      return i;  
    }
    release(&locks[i].lk);
  }
  return -1;  
}

int
israeli_acquire(int lock_id)
{
  struct proc *p = myproc();
  // lock id validation
  if (lock_id < 0 || lock_id >= MAX_LOCKS)
    return -1;

  struct israeli_lock *lock = &locks[lock_id];

  acquire(&lock->lk);
  if (lock->active == 0) {
    release(&lock->lk);
    return -1;
  }

  // If lock is held, add to queue ONCE and sleep
  if (lock->locked) {
    // Check if there is a place in the waiting list
    if (lock->queue_size >= MAX_WAITING) {
      release(&lock->lk);
      return -1;
    }

    // Add process to end of waiting list (happens ONCE)
    lock->queue[lock->queue_size] = p->pid;
    lock->queue_size++;

    // Keep sleeping until lock becomes available OR we're designated as holder
    while (lock->locked && lock->holder_pid != p->pid) {
      sleep((void*)(uint64)p->pid, &lock->lk);  // Sleep on own PID
    }
  }

  // Lock is now free, acquire it
  if (!lock->locked) {
    // Lock was released with no waiters - acquire it
    lock->locked = 1;
    lock->holder_pid = p->pid;
    lock->holder_gid = p->gid;
  }

  release(&lock->lk);
  return 0;
}

int israeli_release(int lock_id)
{
  struct proc *p = myproc();

  // Validate lock_id
  if (lock_id < 0 || lock_id >= MAX_LOCKS)
    return -1;

  struct israeli_lock *lock = &locks[lock_id];

  acquire(&lock->lk);

  // Check if lock is active
  if (lock->active == 0) {
    release(&lock->lk);
    return -1;
  }

  // Check if we're actually holding the lock
  if (lock->holder_pid != p->pid) {
    release(&lock->lk);
    return -1;
  }

  // If waiting list is empty
  if (lock->queue_size == 0) {
    lock->locked = 0;
    lock->holder_pid = -1;
    lock->holder_gid = -1;
    release(&lock->lk);
    return 0;
  }

  // Step 1: Find first same-gid process in queue
  int holder_gid = lock->holder_gid;
  int first_same_gid_index = -1;

  for (int i = 0; i < lock->queue_size; i++) {
    int checking_process_pid = lock->queue[i];
   
    struct proc *waiting_proc = proc_find_by_pid(checking_process_pid);

    if (waiting_proc && waiting_proc->gid == holder_gid) {
      first_same_gid_index = i;
      break;
    }
  }

  // Step 2: Decide which process gets the lock
  int chosen_index;

  if (first_same_gid_index != -1) {
    uint rand_val = lcg_rand() % 100;
    if (rand_val < lock->favoritism) {
      chosen_index = first_same_gid_index;
    } else {
      chosen_index = 0;
    }
  } else {
    chosen_index = 0;
  }

  int new_process_pid = lock->queue[chosen_index];


  for (int i = chosen_index; i < lock->queue_size - 1; i++) {
    lock->queue[i] = lock->queue[i + 1];
  }
  lock->queue_size--;


  lock->locked = 1;
  lock->holder_pid = new_process_pid;


  struct proc *chosen_proc = proc_find_by_pid(new_process_pid);
  if (chosen_proc) {
    lock->holder_gid = chosen_proc->gid;
  }

  wakeup((void*)(uint64)new_process_pid);

  release(&lock->lk);
  return 0;
}


int israeli_destroy(int lock_id)
{
  if (lock_id < 0 || lock_id >= MAX_LOCKS)
    return -1;

  struct israeli_lock *lock = &locks[lock_id];

  acquire(&lock->lk);

  if (lock->active == 0) {
    release(&lock->lk);
    return -1;  // Already destroyed or never created
  }

  //Check if lock is currently held
  if (lock->locked) {
    release(&lock->lk);
    return -1;  
  }

  //Check if there are waiting processes
  if (lock->queue_size > 0) {
    release(&lock->lk);
    return -1; 
  }

  lock->active = 0;
  lock->locked = 0;
  lock->favoritism = 0;
  lock->queue_size = 0;
  lock->holder_pid = -1;
  lock->holder_gid = -1;

  release(&lock->lk);
  return 0;
}

