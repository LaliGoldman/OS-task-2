#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define NPROC 15
#define GROUPS 4

int
main(void)
{
  int lock_id = israeli_create(50);

  if(lock_id < 0){
    printf("israelitest: israeli_create failed\n");
    exit(1);
  }

  lcg_srand(getpid());

  for(int i = 0; i < NPROC; i++){
    int pid = fork();
    if(pid == 0){
      int gid = lcg_rand() % GROUPS;
      setgid(gid);
      if(israeli_acquire(lock_id) < 0){
        printf("israelitest: acquire failed pid=%d\n", getpid());
        exit(1);
      }
      printf("Process %d (gid=%d) acquired the lock\n", getpid(), getgid());
      sleep(10);
      if(israeli_release(lock_id) < 0){
        printf("israelitest: release failed pid=%d\n", getpid());
        exit(1);
      }
      exit(0);
    }
    if(pid < 0){
      printf("israelitest: fork failed\n");
      exit(1);
    }
  }

  for(int i = 0; i < NPROC; i++)
    wait(0);

  if(israeli_destroy(lock_id) < 0){
    printf("israelitest: destroy failed\n");
    exit(1);
  }

  printf("israelitest: OK\n");
  exit(0);
}
